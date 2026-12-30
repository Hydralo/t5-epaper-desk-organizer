# Design rules

Everything on the screen grows out of one thing: the square cell of the clock.

![Icons, numbers, bars, text and tones](screens/design.png)

| Part | Rule | In `canvas.cpp` and `screen.cpp` |
|---|---|---|
| **Icons** | 12 × 12 cells, lines one cell wide. Drawn as text in [`icons.h`](../firmware/src/ui/icons.h). In a heading a cell is 2 px, on a page title 4 px. | `icon()` |
| **Big numbers** | The one number a page is about has the digits of the clock. One per block, never two. | `number()` |
| **Bars** | Separate cells, 20 on the main page. A started bar has at least one, only a complete one has all. | `bar()` |
| **Block heading** | Icon, name in gray, on the right the one thing worth knowing about it. | `heading()` |
| **Page title** | The same, larger, with the time on the right and a line below. | `title()` |
| **Menu** | One line per choice: icon, name, on the right the value it has now. One level, no submenus. | `drawMenu()` |
| **System line** | The last line of every page, see below. | `foot()` |

**The system line** belongs to the screen, not to a widget: whatever a widget draws is cut off above it. It answers three questions, each always in the same place.

| Place | Question | What it can be |
|---|---|---|
| Left | Which mode is the board in? | nothing, or one mode: the pause at night |
| Middle | Where am I? | the pages, and a bell to the left of them while there are notifications: outlined, filled when they are open. It never moves the pages. |
| Right | What does it run on? | the battery or the plug |

A normal state that lasts goes there. What needs somebody goes into the black bar: no Wi-Fi, a low battery. Everything about the data stays with its widget: the city, the source, how old it is. The menu and the other screens without pages use the line for what the button does.

**Text.** Inter in five styles: title 44 bold, date 32, value 26 bold, text 26, label 24 in gray. Rows are 40 px apart, 36 if it is tight.

**Tones.** Black for data, dark gray for labels, light gray for lines and empty cells. Color of filament is the only exception. The dark theme turns the finished picture around, with labels closer to white and thin letters a little heavier, because both fade on black.

**White on black** as a theme is the finished picture inverted on its way to the screen, so nothing is designed twice. Only the QR code and the color of filament are turned back.

**A black field** means "now" or "look here": the current event, the spool in use, the selected line of the menu, the bar at the bottom. Nothing else. The bar lies on top of a page and moves nothing on it.

**Space.** A margin of 28 px and three columns with 32 px between them. A widget is never wider than what it has to say: the printer and Claude keep to one column. The room of a block with nothing to show goes to the nearest one that can use it, or stays empty. A block is a third of the screen wide and half as high as there is room, or a whole column, or two or three of them. In a larger place it says more; the letters stay the same. What does not fit is left out or counted ("+2 more"), never made smaller.
