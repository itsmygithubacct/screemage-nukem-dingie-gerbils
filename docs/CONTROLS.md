# Controls

The keyboard is shared when two people play. Until player 2 joins, every key
below drives player 1. After player 2 presses **2** on the character-select
screen, the arrows and J/K/L belong to player 2 and WASD with F/G/H belong to
player 1.

## Keyboard

### One player

| Action | Keys |
| --- | --- |
| Move | arrows or W A S D |
| Run | double-tap left or right |
| Attack | J, Z or F (keypad 1) |
| Jump | K, X, Space or G (keypad 2) |
| Special | L, C or H (keypad 3) |

### Two players on one keyboard

| Action | Player 1 | Player 2 |
| --- | --- | --- |
| Move | W A S D | arrows |
| Attack | F or C | J, `,` or keypad 1 |
| Jump | G or V | K, `.` or keypad 2 |
| Special | H or B | L, `/` or keypad 3 |

Z, X and Space still drive player 1 in two-player games.

### Everywhere

| Action | Keys |
| --- | --- |
| Confirm a menu choice | Enter, Z, J, F or Space |
| Back | Esc, Backspace or X |
| Pause | Esc or P |
| How to play | F1 or `?` |
| Player 2 joins | 2 (character select) |
| Quit | Q, then Q again to confirm |
| Exit immediately in a terminal | Ctrl+C |

Menus move with the arrows or WASD. On the character-select screen in a
two-player game each player moves their own cursor and locks in with their
attack key; their jump key undoes the choice.

When entering initials for a high score, type letters and digits directly, or
use up/down to change a letter and left/right to move between them.

## Mouse

- Every menu, button and option can be clicked. The wheel scrolls lists and changes option values.
- In play: left button attacks, right button jumps, middle button uses the special (player 1).

## Gamepads

Gamepad 1 drives player 1 and gamepad 2 drives player 2.

| Action | Button |
| --- | --- |
| Move | left stick or d-pad |
| Attack | X or Y |
| Jump | A or RB |
| Special | B or LB |
| Pause / confirm in menus | Start |
| Back in menus / how to play in play | Back (Select) |
| Player 2 joins | Start on gamepad 2 (character select) |

In menus, A confirms and B goes back.

## Terminals without key releases

Terminals that support the Kitty keyboard protocol report key releases, which
lets you hold a direction to walk. On other terminals the game falls back to
treating each key press as a short hold, with key repeat keeping you moving.
That works, but a terminal with the Kitty keyboard protocol (kitty, Ghostty,
WezTerm, foot and others) plays much better, as does the native window
(`--renderer=gl`).

If the window loses focus, every key is released and the game pauses.
