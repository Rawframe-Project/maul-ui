// SPDX-License-Identifier: MIT AND CC0-1.0
// Copyright (c) 2026 Sirac Ozmen
// Evan Wallace, https://madebyevan.com/shaders/fast-rounded-rectangle-shadows
// Copyright (c) Inigo Quilez (sdRoundedBox)
// Copyright (c) 2020 Björn Ottosson (Oklab)
// Copyright (c) 2014 - 2026 Viktor Chlumsky (msdfgen)
//
// The reference renderer's WGSL: the entries of
// quad.vert and quad.frag, line for line.
//
// As quad.frag, it has four parts altered from published code.
// Theirs: Wallace's, the shadow (CC0): Gaussian, Erf, ShadowRow and the
// four samples of Blurred; Quilez's, RoundedRect; Ottosson's, the matrices
// of ToOklab and FromOklab; Chlumsky's, a field's median.
// Ours: WGSL, a corner radius for each corner in the shadow, the spread and the inset of a shadow, premultiplied
// alpha, and everything else.
// Their licenses are in LICENSES/CC0-1.0-wallace.txt,
// LICENSES/MIT-quilez.txt, LICENSES/MIT-oklab.txt and
// LICENSES/MIT-msdfgen.txt.

struct Root {
    frame: vec4f,
}

var<immediate> root: Root;

struct Instance {
    rect: vec4f,
    radii: vec4f,
    fill: vec4f,
    widths: vec4f,
    colors: array<vec4f, 4>,
    tags: vec4u,
}

struct Transform {
    linear: vec4f,
    offset: vec4f,
}

struct Clip {
    rect: vec4f,
    radii: vec4f,
    tags: vec4u,
}

struct Gradient {
    head: vec4u,
    params: vec4f,
    colors: array<vec4f, 4>,
    positions: vec4f,
}

@group(0) @binding(0) var<storage, read> instances: array<Instance>;
@group(0) @binding(1) var<storage, read> gradients: array<Gradient>;
@group(0) @binding(2) var<storage, read> transforms: array<Transform>;
@group(0) @binding(3) var<storage, read> clips: array<Clip>;
@group(1) @binding(0) var imageTexture: texture_2d<f32>;
@group(1) @binding(1) var imageSampler: sampler;

const kShadow = 2u;
const kImage = 3u;
const kGlyph = 4u;
const kLinear = 1u;
const kRadial = 2u;

struct Between {
    @builtin(position) position: vec4f,
    @location(0) local: vec2f,
    @location(1) @interpolate(flat) index: u32,
    @location(2) @interpolate(flat) span: f32,
    @location(3) point: vec2f,
}

// Device pixels a unit of the quad spans, and a logical unit: from the
// transform and the list's scale, or under a projection from the
// fragment's derivatives.
var<private> span: f32;
var<private> unitPixels: f32;
// Whether an image's fragment falls in a gap its spaced tiles leave.
var<private> gapped: bool;

const kCorners = array<vec2f, 6>(vec2f(0.0, 0.0), vec2f(1.0, 0.0), vec2f(0.0, 1.0),
                                 vec2f(0.0, 1.0), vec2f(1.0, 0.0), vec2f(1.0, 1.0));

@vertex
fn vs(@builtin(vertex_index) vertex: u32, @builtin(instance_index) instance: u32) -> Between {
    let scale = root.frame.z;
    let rect = instances[instance].rect;
    let which = instances[instance].tags.z;
    let linear = transforms[which].linear;
    let offset = transforms[which].offset.xy;
    let quadSpan = sqrt(abs(linear.x * linear.w - linear.y * linear.z));
    let corner = kCorners[vertex];
    let local = corner * rect.zw * scale + (corner * 2.0 - 1.0) / max(quadSpan, 1e-3);
    let before = rect.xy + local / scale;
    let after = vec2f(linear.x * before.x + linear.z * before.y + offset.x,
                      linear.y * before.x + linear.w * before.y + offset.y);
    let pixel = after * scale;
    var out: Between;
    out.local = local;
    out.index = instance;
    out.span = quadSpan;
    out.point = after;
    out.position = vec4f(pixel.x * root.frame.x - 1.0, 1.0 - pixel.y * root.frame.y, 0.0, 1.0);
    // Projected: the point of the list through the matrix whose columns
    // follow the list's transforms, root.frame.w the first of their two.
    if (root.frame.w != 0.0) {
        let view = u32(root.frame.w);
        let projection = mat4x4f(transforms[view].linear, transforms[view].offset,
                                 transforms[view + 1u].linear, transforms[view + 1u].offset);
        out.position = projection * vec4f(after, 0.0, 1.0);
    }
    return out;
}

// The signed distance from a point, relative to a rounded rect's
// center, to its edge; radii top-left, top-right, bottom-right,
// bottom-left, y down.
fn roundedRect(p: vec2f, extent: vec2f, radii: vec4f) -> f32 {
    var r = select(select(radii.z, radii.y, p.y < 0.0), select(radii.w, radii.x, p.y < 0.0),
                   p.x < 0.0);
    r = min(r, min(extent.x, extent.y));
    let q = abs(p) - extent + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, vec2f(0.0))) - r;
}

// How much of a pixel a shape covers, from the signed distance to its
// edge in the quad's pixels.
fn coverage(distance: f32) -> f32 {
    return clamp(0.5 - distance * span, 0.0, 1.0);
}

fn cbrt(x: f32) -> f32 {
    return sign(x) * pow(abs(x), 1.0 / 3.0);
}

// A premultiplied linear color in premultiplied Oklab, and back, held to
// the sRGB gamut, as src/color.c converts.
fn toOklab(color: vec4f) -> vec4f {
    let rgb = select(vec3f(0.0), color.rgb / color.a, color.a > 0.0);
    let l = cbrt(0.4122214708 * rgb.r + 0.5363325363 * rgb.g + 0.0514459929 * rgb.b);
    let m = cbrt(0.2119034982 * rgb.r + 0.6806995451 * rgb.g + 0.1073969566 * rgb.b);
    let s = cbrt(0.0883024619 * rgb.r + 0.2817188376 * rgb.g + 0.6299787005 * rgb.b);
    let lab = vec3f(0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
                    1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
                    0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s);
    return vec4f(lab * color.a, color.a);
}

fn fromOklab(lab: vec4f) -> vec4f {
    let alpha = clamp(lab.a, 0.0, 1.0);
    if (alpha == 0.0) {
        return vec4f(0.0);
    }
    let c = lab.rgb / alpha;
    var l = c.x + 0.3963377774 * c.y + 0.2158037573 * c.z;
    var m = c.x - 0.1055613458 * c.y - 0.0638541728 * c.z;
    var s = c.x - 0.0894841775 * c.y - 1.2914855480 * c.z;
    l = l * l * l;
    m = m * m * m;
    s = s * s * s;
    let rgb = vec3f(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
                    -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
                    -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s);
    return vec4f(clamp(rgb, vec3f(0.0), vec3f(1.0)) * alpha, alpha);
}

// A gradient's color at a point of a box, both in pixels: along the line
// through the center at the angle (clockwise from toward the top),
// outward as the ellipse to the farthest corner, or around the center
// from the angle, a turn from 0 to 1.
fn gradientAt(which: u32, p: vec2f, size: vec2f) -> vec4f {
    let count = gradients[which].head.y;
    let d = p - size * 0.5;
    var t = 0.0;
    if (gradients[which].head.x == kLinear) {
        let angle = radians(gradients[which].params.x);
        let direction = vec2f(sin(angle), -cos(angle));
        let span = abs(size.x * direction.x) + abs(size.y * direction.y);
        t = select(0.0, dot(d, direction) / span + 0.5, span > 0.0);
    } else if (gradients[which].head.x == kRadial) {
        let reach = max(size * 0.5 * sqrt(2.0), vec2f(1e-4));
        t = length(d / reach);
    } else {
        // Clockwise from toward the top, y down.
        let turn = atan2(d.x, -d.y) - radians(gradients[which].params.x);
        t = fract(turn / 6.28318530718);
    }
    let positions = gradients[which].positions;
    var color = gradients[which].colors[0];
    for (var i = 1u; i < count; i++) {
        let before = positions[i - 1u];
        let after = positions[i];
        if (t > before) {
            let f = select(1.0, clamp((t - before) / (after - before), 0.0, 1.0), after > before);
            color = fromOklab(mix(toOklab(gradients[which].colors[i - 1u]),
                                  toOklab(gradients[which].colors[i]), f));
        }
    }
    return color;
}

fn box(index: u32, local: vec2f, size: vec2f) -> vec4f {
    let scale = root.frame.z;
    let radii = instances[index].radii * scale;
    // Top, right, bottom and left.
    let widths = instances[index].widths * scale;
    let outer = roundedRect(local - size * 0.5, size * 0.5, radii);
    let low = vec2f(widths.w, widths.x);
    let high = max(size - vec2f(widths.y, widths.z), low);
    let inner = max(radii - vec4f(max(widths.w, widths.x), max(widths.x, widths.y),
                                  max(widths.y, widths.z), max(widths.z, widths.w)),
                    vec4f(0.0));
    let inside = roundedRect(local - (low + high) * 0.5, (high - low) * 0.5, inner);
    let covered = coverage(outer);
    let fill = min(coverage(inside), covered);
    // The side nearest, in its own width.
    let reach = vec4f(local.y, size.x - local.x, size.y - local.y, local.x) /
                max(widths, vec4f(1e-4));
    var side = 0u;
    side = select(side, 1u, reach.y < reach[side]);
    side = select(side, 2u, reach.z < reach[side]);
    side = select(side, 3u, reach.w < reach[side]);
    var color = instances[index].fill;
    let gradient = instances[index].tags.w;
    if (gradient != 0u) {
        let over = gradientAt(gradient, local, size);
        color = over + color * (1.0 - over.a);
    }
    return color * fill + instances[index].colors[side] * (covered - fill);
}

fn gaussian(x: f32, sigma: f32) -> f32 {
    return exp(-(x * x) / (2.0 * sigma * sigma)) / (sqrt(2.0 * 3.14159265) * sigma);
}

fn erf2(v: vec2f) -> vec2f {
    let s = sign(v);
    let a = abs(v);
    var x = 1.0 + (0.278393 + (0.230389 + 0.078108 * (a * a)) * a) * a;
    x *= x;
    return s - s / (x * x);
}

// The blur along x of a row of a rounded rect, its corner's radius.
fn shadowRow(x: f32, y: f32, sigma: f32, corner: f32, extent: vec2f) -> f32 {
    let delta = min(extent.y - corner - abs(y), 0.0);
    let curved = extent.x - corner + sqrt(max(0.0, corner * corner - delta * delta));
    let integral = 0.5 + 0.5 * erf2((x + vec2f(-curved, curved)) * (sqrt(0.5) / sigma));
    return integral.y - integral.x;
}

// How much of a rounded rect, blurred by a Gaussian of sigma, covers a
// point relative to its center.
fn blurred(p: vec2f, extent: vec2f, radii: vec4f, sigma: f32) -> f32 {
    var corner = select(select(radii.z, radii.y, p.y < 0.0), select(radii.w, radii.x, p.y < 0.0),
                        p.x < 0.0);
    corner = min(corner, min(extent.x, extent.y));
    if (sigma < 0.01) {
        return coverage(roundedRect(p, extent, radii));
    }
    let low = p.y - extent.y;
    let high = p.y + extent.y;
    let start = clamp(-3.0 * sigma, low, high);
    let end = clamp(3.0 * sigma, low, high);
    let step = (end - start) / 4.0;
    var y = start + step * 0.5;
    var value = 0.0;
    for (var i = 0; i < 4; i++) {
        value += shadowRow(p.x, p.y - y, sigma, corner, extent) * gaussian(y, sigma) * step;
        y += step;
    }
    return value;
}

fn shadow(index: u32, local: vec2f) -> vec4f {
    let scale = root.frame.z;
    // In pixels from the quad's corner: the blurred shape and the box.
    let origin = instances[index].rect.xy * scale;
    let p = origin + local;
    let shape = instances[index].widths * scale;
    let boxRect = instances[index].colors[0] * scale;
    let boxRadii = instances[index].colors[1] * scale;
    let sigma = instances[index].colors[2].x * scale;
    let inset = instances[index].colors[2].y != 0.0;
    let radii = instances[index].radii * scale;
    let cover = blurred(p - (shape.xy + shape.zw * 0.5), shape.zw * 0.5, radii, sigma);
    let toBox = roundedRect(p - (boxRect.xy + boxRect.zw * 0.5), boxRect.zw * 0.5, boxRadii);
    let inBox = coverage(toBox);
    let coverage = select(cover * (1.0 - inBox), inBox * (1.0 - cover), inset);
    return instances[index].fill * coverage;
}

// Where a point of an image's middle, q along a span, falls: from 0 to 1
// across a tile (across the span when stretched), the same unwrapped for
// gradients, and 1 where spacing leaves a gap. Repeated tiles are
// centred; rounded ones are round(span / tile) to the span; spaced ones
// are whole, with equal gaps before, between and after.
fn tile(q: f32, span: f32, size: f32, mode: f32) -> vec3f {
    if (mode == 0.0 || size <= 0.0) {
        let t = q / max(span, 1e-6);
        return vec3f(t, t, 0.0);
    }
    if (mode == 1.0) {
        let u = (q - span * 0.5) / size + 0.5;
        return vec3f(fract(u), u, 0.0);
    }
    if (mode == 2.0) {
        let u = q * max(floor(span / size + 0.5), 1.0) / max(span, 1e-6);
        return vec3f(fract(u), u, 0.0);
    }
    let n = floor(span / size);
    let g = (span - n * size) / (n + 1.0);
    let k = floor((q - g) / (size + g));
    let within = q - g - k * (size + g);
    let gap = n < 1.0 || k < 0.0 || k >= n || within > size;
    return vec3f(within / size, q / size, select(0.0, 1.0, gap));
}

// Where a point of an image samples along one axis, the same unwrapped,
// and 1 in a gap: within its first inset the first slice, within its last
// the last, the middle stretched or tiled between, each across its part
// of the uv rect; a tiled middle samples half a texel inside its part.
fn along(p: f32, length: f32, low: f32, high: f32, uvLow: f32, uvHigh: f32, start: f32,
         end: f32, size: f32, mode: f32, halfTexel: f32) -> vec3f {
    let first = start + p / max(low, 1e-6) * uvLow;
    let last = end - (length - p) / max(high, 1e-6) * uvHigh;
    let a = start + uvLow;
    let b = end - uvHigh;
    let t = tile(p - low, length - low - high, size, mode);
    let inset = abs(halfTexel);
    let lo = min(min(a, b) + inset, max(a, b) - inset);
    let hi = max(min(a, b) + inset, max(a, b) - inset);
    let middle = select(mix(a, b, t.x), clamp(mix(a, b, t.x), lo, hi), mode != 0.0 && size > 0.0);
    let inFirst = p < low;
    let inLast = p > length - high;
    return vec3f(select(select(middle, last, inLast), first, inFirst),
                 select(select(mix(a, b, t.y), last, inLast), first, inFirst),
                 select(t.z, 0.0, inFirst || inLast));
}

// The uv an image's fragment samples, in logical units within its rect,
// then the same unwrapped, for gradients; gapped set where spacing leaves
// no tile.
fn imageUv(index: u32, local: vec2f) -> vec4f {
    let rect = instances[index].rect;
    let p = clamp(local / root.frame.z, vec2f(0.0), rect.zw);
    let uv = instances[index].colors[0];
    let drawn = instances[index].colors[1];
    let texels = instances[index].colors[2];
    let tiles = instances[index].colors[3];
    let halfTexel = instances[index].widths;
    let x = along(p.x, rect.z, drawn.w, drawn.y, texels.w, texels.y, uv.x, uv.z, tiles.x, tiles.z,
                  halfTexel.y);
    let y = along(p.y, rect.w, drawn.x, drawn.z, texels.x, texels.z, uv.y, uv.w, tiles.y, tiles.w,
                  halfTexel.x);
    gapped = x.z != 0.0 || y.z != 0.0;
    return vec4f(x.x, y.x, x.y, y.y);
}

fn imageColor(index: u32, local: vec2f, size: vec2f, uv: vec2f, dx: vec2f, dy: vec2f) -> vec4f {
    let texel = textureSampleGrad(imageTexture, imageSampler, uv, dx, dy);
    let covered = coverage(roundedRect(local - size * 0.5, size * 0.5, vec4f(0.0)));
    return texel * instances[index].fill * covered;
}

fn glyph(index: u32, local: vec2f, size: vec2f) -> vec4f {
    let uv = instances[index].colors[0];
    let bounds = instances[index].colors[1];
    let at = clamp(mix(uv.xy, uv.zw, local / size), bounds.xy, bounds.zw);
    let texel = textureSampleLevel(imageTexture, imageSampler, at, 0.0);
    let field = instances[index].colors[2].x;
    let median = max(min(texel.r, texel.g), min(max(texel.r, texel.g), texel.b));
    let coverage = select(clamp(0.5 + (median - 128.0 / 255.0) * field * span, 0.0, 1.0),
                          texel.r, field == 0.0);
    let fill = instances[index].fill;
    // A colour glyph's texel is its color, faded by the run's alpha.
    return select(fill * coverage, texel * fill.a, instances[index].colors[2].y != 0.0);
}

// How much of the fragment its clips keep.
// Device pixels a unit of a varying spans at the fragment.
fn footprint(v: vec2f) -> f32 {
    let dx = dpdx(v);
    let dy = dpdy(v);
    return inverseSqrt(max(0.5 * (dot(dx, dx) + dot(dy, dy)), 1e-12));
}

// How much of the fragment its clips keep, at its point of the list.
fn clipped(first: u32, p: vec2f) -> f32 {
    var clip = first;
    var kept = 1.0;
    for (var depth = 0; depth < 16 && clip != 0u; depth++) {
        let which = clips[clip].tags.y;
        let l = transforms[which].linear;
        let d = p - transforms[which].offset.xy;
        let determinant = l.x * l.w - l.y * l.z;
        let q = select(vec2f(-1e9),
                       vec2f(l.w * d.x - l.z * d.y, l.x * d.y - l.y * d.x) / determinant,
                       determinant != 0.0);
        let rect = clips[clip].rect;
        let distance = roundedRect(q - (rect.xy + rect.zw * 0.5), rect.zw * 0.5, clips[clip].radii);
        let inside = clamp(0.5 - distance * unitPixels * sqrt(abs(determinant)), 0.0, 1.0);
        kept *= select(inside, 1.0 - inside, clips[clip].tags.z != 0u);
        clip = clips[clip].tags.x;
    }
    return kept;
}

@fragment
fn fs(in: Between) -> @location(0) vec4f {
    let projected = root.frame.w != 0.0;
    let localPixels = footprint(in.local);
    let pointPixels = footprint(in.point);
    span = select(in.span, localPixels, projected);
    unitPixels = select(root.frame.z, pointPixels, projected);
    let size = instances[in.index].rect.zw * root.frame.z;
    let kind = instances[in.index].tags.x;
    let uvs = imageUv(in.index, in.local);
    let uv = uvs.xy;
    // From the unwrapped uv, so a tile's seam does not pick a coarser level.
    let dx = dpdx(uvs.zw);
    let dy = dpdy(uvs.zw);
    var color: vec4f;
    if (kind == kShadow) {
        color = shadow(in.index, in.local);
    } else if (kind == kImage) {
        color = select(imageColor(in.index, in.local, size, uv, dx, dy), vec4f(0.0), gapped);
    } else if (kind == kGlyph) {
        color = glyph(in.index, in.local, size);
    } else {
        color = box(in.index, in.local, size);
    }
    let at = select(in.position.xy / root.frame.z, in.point, projected);
    return color * clipped(instances[in.index].tags.y, at);
}
