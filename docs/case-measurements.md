# Case measurements and requirements: Freenove 5" board (FNK0115Q)

Measured with digital calipers. All values are in mm. Board coordinates run from the
top-left corner with the screen facing you and the board in landscape (USB-C on the left).
Some values are derived by subtraction from measured ones; the notes say which.

## Requirements

| Item | Decision |
|---|---|
| Board | Freenove ESP32-S3 5", 800x480, landscape |
| Power | USB-C, always plugged in |
| Cable exit | Left edge, cutout lined up with the port, sized for a chunky plug |
| Front | Slightly raised lip around the screen |
| Buttons | RESET and BOOT reachable from outside with the 4.85 mm plastic stylus |
| microSD and other connectors | Sealed in |
| Closing | Two halves (front bezel, back shell), screws, easy to open |
| Closing screws | Everbilt #4 x 1/2" pan-head sheet metal screws (self-tapping, about 2.8 mm) |
| Wall mount | Two up-only keyhole slots in the back, for #8 pan-head screws |
| Desk stand | Separate solid piece, fixed 20 degree tilt, no moving parts, stylus groove |

## Board

| Item | Value | Notes |
|---|---|---|
| PCB | 137 x 84 x 1.61 | |
| Glass | 117.52 x 70.25 | Metal plate behind it is 121 x 77 |
| Glass position | 9.22 from left, 5.76 from top | Right margin 10.26 and bottom margin 7.99 are derived |
| Lit area | 108.2 x 65 | x 14.52 to 122.72, y 7.76 to 72.76 (derived) |
| Glass borders around lit area | left 5.3, top 2.0 | Right 4.02 and bottom 3.25 are derived. Top is the thinnest |
| Glass front to PCB front | 5.5 | |
| Total thickness, glass to tallest back part | 12.4 | Parts sum to 11.61, so about 0.8 mm is unexplained |
| Back clearance to plan for | 5.3 | 12.4 - 5.5 - 1.61, the safe (larger) figure |

## Mounting holes

About 3.1 diameter (not fully confident; check with an M3 screw or a 3 mm drill bit).
Centers, derived from edge distances and spacing:

| Hole | X from left | Y from top |
|---|---|---|
| Top-left | 3.49 | 3.75 |
| Top-right | 133.59 | 3.75 |
| Bottom-left | 3.49 | 80.85 |
| Bottom-right | 133.59 | 80.85 |

The holes sit very close to the board edge, so posts merge into the corner walls. Keep the
bottom-left post to about 6 mm across: the speaker connector starts only about 1.4 mm
beyond it.

## Connectors and buttons (all on the back face)

| Item | Size | Position |
|---|---|---|
| USB-C | 9.2 wide, 3.3 tall | Left edge, flush with it, top edge 37.6 from top, center 42.2 from top |
| BOOT button | 3.5 along edge x 2 deep, 2.6 tall | Center 21.25 from bottom (62.75 from top), 5.4 from right edge (131.6 from left) |
| RESET button | 3.5 along edge x 2 deep, 2.6 tall | Center 31.05 from bottom (52.95 from top), 5.4 from right edge (131.6 from left) |
| Speaker connector | 7.8 wide x 4.1 deep x 4.5 tall | Flush with the bottom edge, x 7.9 to 15.7 from left. Tallest part on the back |

- Buttons are pressed from above, so each gets a hole through the back shell,
  about 5.3 diameter for the 4.85 stylus. The centers are 9.8 apart.
- The BOOT bottom edge is 19.5 above the board's bottom edge, and the RESET top edge is
  13.3 above the BOOT bottom edge (so RESET spans 29.3 to 32.8 from the bottom).
- Nothing sticks out past a board edge.

## Other measurements

| Item | Value |
|---|---|
| Metal plate inset from PCB edges | 7.7 left, 8.2 right, 4.1 top, 4.1 bottom |
| ESP32 module height | 3.1 (tallest back part besides the bottom-edge connectors) |
| USB-C cable plug housing | 11 x 6 |
| Stylus | 4.85 diameter, 84.2 long |

## Design as modeled

Onshape document `flightwall-case`: `Case` tab (shell and bezel), `Stand` tab, `Assembly 1`
(fit check). Sizes are variables in each tab's Variable Table. Onshape is the source of
truth if it differs from this file.

In Onshape, Y runs up from the board's **bottom** edge (84 minus the "from top" figures
above). Z is 0 at the PCB back face, positive toward the screen.

### Case (142.8 x 89.8 x 17.91 outside)

| Feature | Values |
|---|---|
| Fit | clearance 0.4, wall 2.5 |
| Back shell | 9.3 deep: floor 4, back clearance 5.3 |
| Front bezel | 8.61 tall: PCB 1.61, glass stack 5.5, raised lip 1.5 |
| Window | 109.8 x 66.6, lower-left at x 13.72, y 10.44 |
| Screw posts | 6 diameter; shell hole 3.2, head recess 6.2 x 2.2 deep; bezel pilot 2.2 x 5 deep |
| Screw hole skin | 0.2 layer across the bottom of each recess so it prints cleanly; pierce after printing |
| Button holes | 5.3 diameter at x 131.6, y 21.25 and 31.05 |
| USB opening | 12 wide, 9 tall, center y 41.8, 2.65 below the PCB back face |
| Keyholes | at x 13 and 124, y 70: entry 10, slot 5 wide running up 9. Screws go 111 apart |
| Keyhole pockets | 2 deep, closed by a printed cover (walls 1, roof 1, 1.5 space under the screw head) |

### Desk stand

| Feature | Values |
|---|---|
| Base | 100 wide, 70 deep, 18 tall (90 deep was suggested to resist tipping) |
| Slot | 18.5 wide, leaning back 20 degrees, floor center 22 from the front and 6 up |
| Stylus groove | 88 x 6.5 x 3 deep, center 7 from the front, 2.5 chamfer |
| Kickstand | 20 wide, 10 foot, flat 10 pad touching the case back, 55 above the table, about 4 fillet at the base |

## Printing (Bambu P1S)

- PLA, 0.2 layers, 3 wall loops, 20% infill, no supports, textured PEI plate, door open.
- Back shell floor down, bezel front face down (rotate 180 about X), stand on its base.
- Export only `Back shell`, `Bezel` and `Stand` (STL, millimeters). Load as separate objects.
- Corner test piece: in Bambu Studio's cut tool, rotation Y 90 with movement -41.4 (keep the
  left piece), then rotation X 90 with movement 11.9 (keep the top piece), both with
  "Keep orientation". Result: 30 x 56.8 (screw post, keyhole, USB notch).

## Status (2026-12-22)

- Corner test printed. It showed stringing inside the screw recess (fixed by the 0.2 skin)
  and the USB plug rubbing toward the back (opening made taller and moved back).
- First full print of the back shell and bezel started. The stand has not been printed.
- Not yet checked on a real print: how the whole board sits, button alignment, the revised
  USB opening, and the screws in the posts and keyholes.
