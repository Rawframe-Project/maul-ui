// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Walks a sample with VoiceOver on macOS or NVDA on Windows through
// Guidepup, as tools/screen_reader_walk.sh walks one with Orca:
//
//   node tools/screen_reader/walk.mjs <sample> <steps> <out-dir> ...
//
// Several samples, three arguments each, are walked one after another in
// one session of the reader.
//
// A sample's .js (an Emscripten build) is a web sample: served with a
// page holding its canvas and opened in Chrome through Puppeteer, which
// must be installed beside this script.
//
// The machine is set up first by Guidepup's setup (`npx @guidepup/setup
// setup --ci`, then `install voiceover` or `install nvda`), and
// @guidepup/guidepup is installed where Node finds it. Each
// sample, built with a window, starts and is given the keyboard; the
// screen reader starts; the steps go to it as keys, in the steps files'
// form (key, type, hold, wait, focus, line, expect, heard). <out-dir> receives
// speech.txt, a line per utterance, steps.txt, each step with what was
// said after it (and, on the web, what the page had focused; on Windows,
// what UI Automation reports focused), on macOS
// stack.txt, the sample's threads as the walk ends, and on the web
// tree.json, the browser's accessibility tree at the end. The exit
// status is 1 when a phrase expected was not said after the one listed
// before it, a phrase heard was not said in reply to its step, or
// nothing was, in any walk.

import { nvda, voiceOver } from "@guidepup/guidepup";
import { spawn, spawnSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { createServer } from "node:http";
import { createRequire } from "node:module";
import { basename, dirname, extname, join } from "node:path";
import { setTimeout as sleep } from "node:timers/promises";

const walks = process.argv.slice(2);
if (walks.length === 0 || walks.length % 3 !== 0) {
  console.error("usage: walk.mjs <sample> <steps> <out-dir> ...");
  process.exit(2);
}
const mac = process.platform === "darwin";
const reader = mac ? voiceOver : nvda;

// xdotool's key names as Guidepup names them.
const keys = {
  space: "Space",
  Return: "Enter",
  BackSpace: "Backspace",
  Delete: "Delete",
  Up: "ArrowUp",
  Down: "ArrowDown",
  Left: "ArrowLeft",
  Right: "ArrowRight",
};
// A word's move is Control and an arrow on Windows, Option and one on
// macOS.
const modifiers = { ctrl: mac ? "Option" : "Control", shift: "Shift", alt: mac ? "Option" : "Alt" };

const keyOf = (name) => keys[name] ?? name;
// What a step waits for the sample and the reader to settle: longer on
// macOS, where the runner's virtual GPU keeps the sample's main thread
// waiting for a drawable a third of the time.
const settle = mac || walks[0].endsWith(".js") ? 4000 : 2500;

// The sample's window brought to the front, by its process: a program
// started from a shell is not activated on macOS, and Windows gives the
// foreground only to whom the user last worked with.
function front(pid) {
  const [command, args] = mac
    ? ["osascript", ["-e", `tell application "System Events" to set frontmost of ` +
                           `(first process whose unix id is ${pid}) to true`]]
    : ["powershell", ["-NoProfile", "-Command",
                      `(New-Object -ComObject WScript.Shell).AppActivate(${pid})`]];
  const result = spawnSync(command, args, { encoding: "utf8" });
  console.log(`front: ${result.status} ${result.stdout.trim()} ${result.stderr.trim()}`);
}

// A web sample (its .js): served with a page holding the canvas Maul
// Window draws into, as test/web_runner.cjs serves it, and opened in a
// Chrome with a window, through the Puppeteer installed beside this
// script; the browser is the process brought to the front. Any other
// sample is run.
async function startWeb(script) {
  const types = { ".js": "text/javascript", ".wasm": "application/wasm" };
  const page = `<!doctype html><html><head><meta charset="utf-8"><title>${basename(script)}</title>
</head><body style="margin:0"><canvas id="page-canvas" style="width:400px;height:300px"></canvas>
<script>var Module = {arguments: []};</script><script src="${basename(script)}"></script></body></html>`;
  const server = createServer((request, response) => {
    const name = decodeURIComponent(new URL(request.url, "http://localhost").pathname);
    if (name === "/") {
      response.writeHead(200, { "Content-Type": "text/html" });
      response.end(page);
      return;
    }
    try {
      const body = readFileSync(join(dirname(script), basename(name)));
      response.writeHead(200, { "Content-Type": types[extname(name)] ?? "application/octet-stream" });
      response.end(body);
    } catch {
      response.writeHead(404);
      response.end();
    }
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  const puppeteer = createRequire(import.meta.url)("puppeteer");
  const browser = await puppeteer.launch({
    headless: false,
    defaultViewport: null,
    args: ["--force-renderer-accessibility", "--enable-unsafe-webgpu", "--enable-unsafe-swiftshader",
           "--ignore-gpu-blocklist", "--enable-features=Vulkan", "--use-vulkan=swiftshader",
           "--use-webgpu-adapter=swiftshader", "--window-size=1000,800", "--no-first-run"],
  });
  const tab = (await browser.pages())[0] ?? (await browser.newPage());
  tab.on("console", (message) => console.log(`page: ${message.text()}`));
  // A page on SwiftShader has taken more than Puppeteer's 30 s to load.
  await tab.goto(`http://127.0.0.1:${server.address().port}/`, { timeout: 120000 });
  const adapter = await tab.evaluate(async () => {
    const found = navigator.gpu ? await navigator.gpu.requestAdapter() : null;
    return found ? `${found.info?.vendor} ${found.info?.architecture} ${found.info?.description}` : "none";
  });
  console.log(`webgpu adapter: ${adapter}`);
  // The keys go to the page, not the browser's toolbar: the tab brought
  // forward and its body focused, before the hidden button that enables
  // the page's accessibility tree.
  await tab.bringToFront();
  await tab.evaluate(() => {
    document.body.tabIndex = -1;
    document.body.focus();
    // Every click, by its target, for steps.txt: whether a reader's press
    // reached the page, and where.
    globalThis.muiClicks = [];
    document.addEventListener("click", (e) => globalThis.muiClicks.push(e.target.tagName), true);
  });
  const title = await tab.title();
  console.log(`page title: ${title}`);
  return {
    pid: browser.process().pid,
    // What the page has focused, for steps.txt, with whether the page
    // has the system's focus, how many elements the ARIA adapter shows
    // (none before its tree is enabled), a field's selection, whether the
    // enabling button is there and the clicks since the last step.
    focused: () =>
      tab.evaluate(() => {
        const element = document.activeElement;
        const where = element ? `${element.tagName} ${element.getAttribute("role") ?? ""} ` +
          `"${element.getAttribute("aria-label") ?? element.textContent.slice(0, 30)}"` : "none";
        const shown = document.querySelectorAll("[id^=mui][id*='-']:not([aria-live])").length;
        const field = element && "selectionStart" in element && element.selectionStart !== null
          ? ` selection=${element.selectionStart}-${element.selectionEnd}` : "";
        const button = document.querySelector("button") ? " button" : "";
        const clicks = globalThis.muiClicks.splice(0).join(",");
        return `${where} focus=${document.hasFocus()} elements=${shown}${field}${button}` +
          (clicks ? ` clicks=${clicks}` : "");
      }),
    // Whether the page has the system's focus: its window is the one the
    // reader's keys go to.
    hasFocus: () => tab.evaluate(() => document.hasFocus()),
    tree: async () => JSON.stringify(await tab.accessibility.snapshot()).slice(0, 4000),
    stop: async () => {
      await browser.close();
      server.close();
    },
  };
}

// On Windows, the element UI Automation reports focused, for steps.txt:
// its name, control type and process, from a client apart from the
// reader, so a step the reader said nothing after tells whether the
// focus had moved.
function uiaFocus() {
  const script = "Add-Type -AssemblyName UIAutomationClient; " +
    "$e = [System.Windows.Automation.AutomationElement]::FocusedElement; " +
    "if ($e) { $c = $e.Current; '{0} / {1} / {2}' -f $c.Name, $c.ControlType.ProgrammaticName, $c.ProcessId }";
  const result = spawnSync("powershell", ["-NoProfile", "-Command", script],
                           { encoding: "utf8", timeout: 20000 });
  return (result.stdout ?? "").trim() || `none (${result.status})`;
}

let listening = false;
// Starts the reader for the first walk, and has it forget for the next
// what it said in the one before.
async function listen() {
  if (listening) {
    await reader.clearSpokenPhraseLog();
    return;
  }
  await reader.start({ capture: true });
  listening = true;
}

// Walks one sample and tells whether the reader said what its steps
// expect.
async function walk(sample, steps, out) {
  mkdirSync(out, { recursive: true });
  const web = sample.endsWith(".js");
  // A browser takes long to start and keeps the machine busy meanwhile,
  // so the reader starts first for a web sample, after the sample
  // otherwise; a walk after the first finds it running.
  if (web) {
    await listen();
  }
  const app = web ? await startWeb(sample) : spawn(sample, [], { stdio: "ignore" });
  await sleep(web ? 10000 : 5000);
  if (!web) {
    await listen();
  }
  await sleep(2000);
  // The browser's window by its process, as the sample's: by its title
  // Windows never found it, and a walk whose keys went to another window
  // heard nothing. A page is asked whether it has the focus, again until it
  // does.
  front(app.pid);
  await sleep(3000);
  for (let tries = 0; web && tries < 5 && !(await app.hasFocus()); tries++) {
    front(app.pid);
    await sleep(2000);
  }
  if (web) {
    console.log(`page focused: ${await app.hasFocus()}`);
  }
  const told = [];
  const expected = [];
  const unheard = [];
  let said = 0;
  // Where the speech in reply to the last key, text or held key starts.
  let acted = 0;
  for (const line of readFileSync(steps, "utf8").split("\n")) {
    const [verb, ...rest] = line.trim().split(/\s+/);
    if (verb === "" || verb.startsWith("#")) {
      continue;
    }
    if (verb === "expect") {
      expected.push(rest.join(" "));
      continue;
    }
    if (verb === "heard") {
      // Said in reply to that step or the steps since it (focus, wait),
      // not before it: a reader reading the page as it loads says a name
      // a Tab must reach.
      const phrase = rest.join(" ");
      const reply = (await reader.spokenPhraseLog()).slice(acted).join("\n").toLowerCase();
      if (!reply.includes(phrase.toLowerCase())) {
        unheard.push(phrase);
      }
      continue;
    }
    if (verb === "key" || verb === "type" || verb === "hold") {
      acted = said;
    }
    if (verb === "key") {
      await reader.press(keyOf(rest[0]));
    } else if (verb === "type") {
      await reader.type(rest.join(" "));
    } else if (verb === "hold") {
      await reader.press(`${modifiers[rest[0]] ?? rest[0]}+${keyOf(rest[1])}`);
    } else if (verb === "focus") {
      // The reader asked to say what has the focus (NVDA's Insert+Tab), as
      // a user does; where the reader has no such command, nothing.
      const command = reader.keyboardCommands?.reportCurrentFocus;
      if (command) {
        await reader.perform(command);
      }
    } else if (verb === "line") {
      // The reader asked to read the line at the caret (NVDA's Insert+Up,
      // VoiceOver's VO+L) once the key before it has settled. NVDA reads
      // the line after Up or Down only once the caret has moved, and waits
      // for the move only briefly: on a busy runner it read the line the
      // caret had left.
      const command = reader.keyboardCommands?.readLine;
      if (command) {
        await reader.perform(command);
      }
    } else if (verb === "wait") {
      await sleep(Number(rest[0]) * 1000);
    } else {
      console.error(`unknown step: ${verb}`);
    }
    await sleep(settle);
    const log = await reader.spokenPhraseLog();
    const where = web ? ` [${await app.focused()}]`
      : process.platform === "win32" ? ` [uia ${uiaFocus()}]` : "";
    told.push(`${line.trim()}\t${log.slice(said).join(" | ")}${where}`);
    said = log.length;
  }
  const log = await reader.spokenPhraseLog();
  // A browser closes before its reader stops, the reverse of their start: a
  // reader stopped under a running Chrome heard nothing on the next try.
  if (web) {
    writeFileSync(`${out}/tree.json`, await app.tree());
    await app.stop();
  }
  // Where the sample's threads are, should it have stopped answering.
  if (mac && !web) {
    spawnSync("sample", [String(app.pid), "2", "-file", `${out}/stack.txt`]);
  }
  if (!web) {
    app.kill();
  }
  writeFileSync(`${out}/speech.txt`, log.join("\n") + "\n");
  writeFileSync(`${out}/steps.txt`, told.join("\n") + "\n");
  console.log(told.join("\n"));
  // Each phrase is looked for past the one before it, so text typed into
  // the wrong field, with the field's name said only later, fails.
  const speech = log.join("\n").toLowerCase();
  const missing = [];
  let from = 0;
  for (const phrase of expected) {
    const wanted = phrase.toLowerCase();
    const at = speech.indexOf(wanted, from);
    if (at < 0) {
      missing.push(phrase);
    } else {
      from = at + wanted.length;
    }
  }
  for (const phrase of missing) {
    console.error(`not said in order: ${phrase}`);
  }
  for (const phrase of unheard) {
    console.error(`not said in reply to its step: ${phrase}`);
  }
  return log.length !== 0 && missing.length === 0 && unheard.length === 0;
}

// One session of the reader for all the samples: each start is one more
// that may time out on a runner (VoiceOver's has), and a user's reader
// runs before the program does.
let passed = true;
try {
  for (let at = 0; at < walks.length; at += 3) {
    console.log(`walk: ${basename(walks[at])}`);
    passed = (await walk(...walks.slice(at, at + 3))) && passed;
  }
} finally {
  if (listening) {
    await reader.stop();
  }
}
process.exit(passed ? 0 : 1);
