# Scrolling and lists

Scrolling is the library's because it touches every stage: layout measures what scrolls, painting moves it, hit testing and navigation look through it, and input moves it. Virtual lists build on scroll containers so that a list of a hundred thousand items costs what its viewport shows.

## Contents

- [Scroll containers](#scroll-containers)
- [Keys and the wheel](#keys-and-the-wheel)
- [Motion](#motion)
- [Touch, flings and overscroll](#touch-flings-and-overscroll)
- [Virtual lists](#virtual-lists)

## Scroll containers

A node whose layout property `scrollAxes` names an axis is a scroll container ([scroll.c](../../src/scroll.c)). It clips its children at its rounded padding box, and its flex automatic minimum is 0, as CSS's.

Layout measures its extent logically from the start: the furthest end of its children's margin boxes (border boxes for absolute children) plus its end padding, at least its padding box. Offsets are logical, clamped between 0 and the extent less the padding box, and kept there by later layouts. A node that stops scrolling drops its offset.

Painting draws the children unscrolled through a transform per scroll container, its offset composed with its ancestors' and rounded to device pixels ([Draw list](draw-list.md#clips-and-transforms)). A build whose only change is offsets rewrites the transform table and keeps the commands, so scrolling alone costs one entry per container. Hit testing, pointer records, directional navigation and layers add the offsets of scrolling ancestors.

`muiNode_ScrollIntoView` scrolls each scrolling ancestor, nearest first, as CSSOM View's `nearest` does, and focus moved by navigation scrolls into view the same way. `muiNode_GetScrollThumb` places a scrollbar thumb on a host's track.

## Keys and the wheel

- **Wheel.** `muiNode_RouteWheel` is routed from the node under its point. Unhandled, it scrolls the nearest scroll container from there up that can move that way, not past the given root or a layer's root, by the scroll rule's step a detent (`muiContext_SetScrollRule`, 100 by default). The container keeps later turns while they come within the rule's latch time (500 ms), as Firefox's wheel transaction, so a list at its end does not hand a turn to the page behind it. Shift turns a vertical-only turn horizontal.
- **Arrows and directions.** With the focus in a scroll container along its axis, an arrow or navigation direction follows Android's `ScrollView`: the focus moves to the candidate inside when it lies within half a scrollport of the visible part, else the container steps a line (40 units). At its end the focus moves as anywhere else.
- **Pages.** Page keys and Space step the vertical scroll container holding the focus by 0.875 of a page, and Home and End go to its ends.

## Motion

Whole detents and key steps move toward a target over 150 ms with a cubic ease out, and a further step retargets from where it is ([scroll.c](../../src/scroll.c)). Fractional deltas, from smooth wheels and touchpads, apply at once. Reduced motion and a time of 0 jump. Steps advance in `muiNode_ComputeLayout` with its time and keep `muiNode_IsUpdatePending` true. Setting an offset or scrolling into view stops them. Up to eight containers ease at once; a ninth jumps.

## Touch, flings and overscroll

For touch and pens, a scroll container is a drag node too where no nearer node takes drags. Its drag records, when dispatched, pan it opposite the pointer's offset from the drag's start ([scroll_pan.c](../../src/scroll_pan.c)).

A drag that is not cancelled ends in a fling at the velocity of a least squares line through the moves of its last 100 ms, from 50 to 8,000 units a second. The fling is [Maul Tween](https://github.com/Rawframe-Project/maul-tween)'s decay, keeping the rule's `decelerationRate` of its speed a millisecond (0.998, iOS's; `mtwnMakeDecayFromDeceleration`, `-1000 ln r` a second by Maul Tween's logarithm, `mtwnSampleDecay`), until it is under 10 units a second or meets a limit. A press, a step or setting the offset stops it, and reduced motion skips it.

Overscroll is off by default, as on desktop browsers. With the rule's `overscroll` on:

- a pan past a limit keeps the offset at the limit and moves the children on by iOS's rubber band, `c x d / (c x + d)` with `c` 0.55 for `x` past the limit in a scrollport of `d` (Maul Tween's `mtwnApplyRubberBand`, in double and rounded once), drawn and hit but not counted as offset;
- released, it springs back on a critically damped spring of 14.14 radians a second, Flutter's iOS spring (stiffness 100 over mass 0.5; `mtwnSampleSpring`), and a pan catching it continues from where it is;
- the band never reaches `d`, so no pan shows an overscroll of the scrollport or more, though a fast fling's spring or layout shrinking the scrollport can leave one. A pan catching one there takes, past that limit and for as long as it lasts, a band twice as wide as the overscroll it caught, so it still goes on from where it is; the next pan takes the scrollport's band again. Twice is the library's own choice, not a platform value: what iOS does in this case has not been checked on a device;
- a fling meeting a limit springs on past it at the speed it met it, on the same spring: Maul Tween's bounded decay (`mtwnSampleBoundedDecay`), which hands over at the exact time the fling reaches the limit, all in closed form;
- a step or setting the offset takes it back at once, as reduced motion does.

Without overscroll a fling stops at the limit. So does a fling that began outside the limits, layout having moved one behind it, whichever way it moves.

## Virtual lists

A scroll container may be a list of many items, each fixed in extent or estimated until measured, with a gap and an overscan ([virtual.c](../../src/virtual.c)). Estimated extents live in a Fenwick tree per list, out of `limits.virtualItems`, so the offset of an item and the item at an offset each cost O(log n). Each place of the tree is the sum of the places under it and its own item, in a fixed order. A measure sets the places above its item again from those parts, in O(log² n), rather than adding its change to them: an added change can be lost to rounding, as when an item estimated far above its measure cancels the sums it is in. So the tree always holds what building it from the sizes gives.

- After each layout the window of items that should exist is found from the scroll offset and reported by `mui_notificationWindowChanged` when it changes. The host realizes it, binding child nodes to indices (`muiNode_BindVirtualItem`).
- Bound items leave the flow, stretch across the list's content box, are measured into their extents and placed at their offsets. The list's extent covers every item, realized or not, so scrolling is not clamped to what exists.
- Items are inserted, removed and moved by index ([virtual_edit.c](../../src/virtual_edit.c)). Their extents go with them and bound nodes follow their items. The tree is built again from the edited item on, as no sum before it holds one from there: an item added at the end of a list costs the same at any length, one at the start costs by the length, some 7 us for 10,000 items and 140 us for 200,000 (x64). A removed item's node stays out of the flow, placed nowhere, until the host destroys or rebinds it.
- The offset moves by whatever changed above the viewport's start, as does an item above it measured anew, so what is shown stays put, as CSS's scroll anchoring does. A step, a fling and a drag under way move with it and go on from there. An edit brings the offset, the extent and the bound items' rectangles up to date together, so that input before the next layout finds them agree; only after a removal the extent stays the longer one it was until that layout, which then holds the offset within the new one.
- A list set anew keeps the item it showed first where it was once the host binds that item's node again, wherever the item now is, as ItemsRepeater's reset with keys does. Until the next layout its offset, extent and rectangles stay those of the list as it was; the layout then moves the offset by as much as that item moved, so what input did in between is kept. An offset the host sets in between is one in the list as it was, and moves on the same way.

A long list has an origin ([virtual_origin.c](../../src/virtual_origin.c)). An item is drawn at its place less the scroll offset, and both are floats: 4 million units down a float steps by half a unit, so their difference is as coarse, and a small scroll does nothing. Past 524,288 units the scroll offset, the extent and the items' rectangles are therefore measured from an origin near what the list shows, kept in a double.

- The origin lies on a multiple of 262,144 units, one to two such steps behind the offset when it moves. It stays until the offset is more than 524,288 past it or less than 131,072, so items keep their rectangles while the list scrolls. An offset from it steps by 1/32 of a unit at most.
- It moves after a layout, and when an offset is set. A step, a fling and a drag under way move with it, and an offset at the list's end stays at the end.
- Painting, hit testing and accessibility add an item's rectangle and its list's offset, and know nothing of it. Only what reads an offset or an item's rectangle from the list's start adds it back (`muiVirtualWhole`, `muiVirtualWholeRect`).
- A list shorter than that, and one with a child that is no item, which layout places from the list's start, keep their start as the origin.

Accessibility reads a virtual list's children in item order and gives each bound item its position in the set ([Accessibility](accessibility.md)).
