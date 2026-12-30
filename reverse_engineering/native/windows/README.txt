BATTLEZONE (PSP), NATIVE WINDOWS BUILD

The program contains code made from the game, so don't share this folder.
Everyone builds it from their own USA disc (ULUS-10156).


FIRST START
1. Put this folder somewhere normal, such as C:\Games\Battlezone PSP, and
   not in Program Files.
2. Put your disc image (the .iso file) in the "disc" folder.
   It is only read. Leave it there: the game plays from it.
3. Start "Play.bat". If Windows warns about an unknown program, that is
   because the build isn't signed.

You need 64-bit Windows 10 or 11 and a graphics driver with Vulkan.


KEYS (Esc opens the menu, where you can change them)
  W A S D          drive and steer
  Q / E            strafe left / right
  Left Shift       nitro (the same as Q and E together)
  Space            fire, and confirm in menus     (Cross; also left mouse)
  F                second weapon                  (Square; also right mouse)
  R                third weapon, and back         (Circle; also middle mouse)
  C                special                        (Triangle)
  Arrow keys       menus                          (D-pad)
  Enter            Start (pause)
  Backspace        Select
A gamepad works too.


TWO COPIES ON ONE PC
Start "Two copies on this PC.bat". It opens two game windows and a small
server window. In both, open the game's multiplayer menu. One player
creates a game, the other joins it. Keys go to the window you clicked last.
Close the server window when you're done.


TWO PCs
Both PCs need this same build and their own disc image.
1. On the first PC, start Play.bat, press Esc, open Network, and choose
   "Host a session". If Windows Firewall asks, allow it on private networks.
2. On the second PC, open the same page. The first PC shows up under
   "Join a session". If it doesn't, type the address the first PC shows.
3. Close the menu on both, then open the game's own multiplayer menu.
The host uses TCP ports 27312 and 27313, and UDP port 27314.
It does not work with a real PSP or with PPSSPP.


IF SOMETHING GOES WRONG
If Windows says vulkan-1.dll is missing, update your graphics driver.
Otherwise look in the "logs" folder: player1.txt, player2.txt (second copy)
and setup.txt. The run before is kept with "(previous)" in its name.

Saves are in player1\ms0 and player2\ms0. To start over, delete the
player1 or player2 folder; that deletes its saves too.
