Romance of the Three Kingdoms IV with Power Up Kit
English Enhanced Patch 1.0 by Motrini (made with Claude)
Unofficial fan project
https://github.com/MiHengZ/sangokushi-4-puk-english-enhanced
====================================================================

The English side starts the game with the full map modifications and
the English translation. Translated are the menus, the
strategy map, battles and duels, what the officers say, advice, story
events, biographies, item texts, the endings, the officer, city and
portrait editors, Sound Mode and the story text of the opening and
closing films. The title logo, the opening credits and the rulers'
characters on the flags stay as they are.

The Japanese game stays as it is: no original file is changed.


Installation
------------
1. Unpack the whole zip file anywhere and run San4WPK_EN_Patcher.exe.
   It finds the game through Steam; if it does not, press Browse... and
   choose the folder that contains San4WPK.exe. Then press Install.
2. In Steam, right-click the game > Properties > General > Launch
   Options, and paste the line the patcher shows (it is already on the
   clipboard). It looks like this:
     "D:\SteamLibrary\steamapps\common\San4WPK\San4WPK_EN_Launcher.exe" %command%

The patcher only adds files. If you prefer to do it by hand, copy
San4WPK_EN_Launcher.exe, README_EN.txt and the English folder into the
game folder instead of step 1.

Pressing Play in Steam now opens the bilingual launcher. To go back to
the original launcher, clear the Launch Options.


Using the launcher
------------------
- The list at the top right switches between Japanese and English. It
  changes the launcher and the version of the game that starts, and is
  remembered.
- Japanese starts the original San4WPK.exe, without any modification.
- English starts English\San4WPK_EN.exe. The launcher makes this file
  the first time, as an exact copy of your own San4WPK.exe, and renews
  it if Steam updates the game.
- Settings (English side) holds the screen and map options, with the key
  that changes each of them in the game.


English version: full map
-------------------------
- The strategy map shows the whole of China without scrolling.
- The picture fills the whole screen or window in any shape (16:9,
  16:10 ...) without being stretched. Around the whole map, and in
  menus and battles, the game's own background pattern continues to
  the edges.
- Shift+F9: window shape - 16:9, 16:10 or the shape of the whole map.
  Full screen always has the shape of the display.
- Mouse wheel or F9: zoom. The levels are the whole map, the full width
  of the map (scrolls up and down; for wide windows and screens), and
  the two views of the original game, 592 and 480 pixels high and as
  wide as the screen allows. It also works while windows are open on
  the map, and is remembered.
- Windows and panels keep the same size at every zoom level. F8 changes
  that size in half steps.
- In battles, F8 changes the size of the battlefield, up to the full
  height or width of the screen. The windows keep their size and can be
  dragged anywhere, also beside the battlefield.
- In duels, F8 changes the size of the duel.
- A mouse click skips the dragons before a battle. The launcher can
  switch this off, and also the small messages about sizes and modes.
- W A S D: move smoothly over the map when zoomed in (while no other
  window than the city window is open).
- Esc: close the game, like the X of the window; the game asks first,
  and Esc again cancels. During the intro film, Esc skips it.
- When zoomed in, click the edge of the map or the small map to scroll.
- The panel with the small map and the command buttons can be dragged
  by its frame or by the gaps between its buttons, also onto the
  background beside the map. The city window below it moves along, and
  can be used to drag it too, so room for it is kept at the bottom.
  The place is the same for all zoom levels and is remembered.
- Windows and panels follow the mouse while they are dragged.
- Lists: the mouse wheel over a list scrolls it, and the list follows
  the slider of its scroll bar at once. W A S D scroll an open list
  up, left, down and right.
- F11 or Alt+Enter: full screen on / off.
- Shift+F11: picture mode - Crisp, Pixel perfect or Blended edges.
- The window can be resized; its size and place are remembered.
- Settings: English\San4FullMap.ini   Log: English\San4FullMap.log
  Delete the Panel lines in the settings to put the panel back.
  Interface=200 is the size of the windows in percent (0 = automatic).
  Battle=350 is the size of the battlefield in percent (0 = automatic).
  Duel=300 is the size of the duels in percent (0 = automatic).
  Messages=0 hides the small messages about sizes and modes.
  SkipDragons=0 always plays the dragons to the end.
  AutoZoom=0 under [Window] stops battles and menus being enlarged.
  Direct3D=0 goes back to the classic Windows output, 2 is Direct3D 9
  (see below). SteamOverlay=0 leaves the Steam overlay out.
  Sound=0 plays music and effects the classic Windows way.
  SoundRaw=0 lets Windows apply its sound effects to the game and films.


Recording and overlays
----------------------
The picture goes to the screen through Direct3D, so that the Steam
overlay, the recorders of graphics drivers and OBS Game Capture can
find the game. Nvidia's recorder only accepts the game in full screen
(F11). If the picture stays black, flickers or runs badly, set
Settings > Graphics (under "Graphics and sound output") to "Direct3D 9"
or to "Classic Windows (GDI)". With GDI those programs no longer see the game, only the desktop
or the window. The game also changes to it by itself when Direct3D does
not work.

Music and effects are played through WASAPI, the modern Windows sound
interface, and ask Windows to leave them unprocessed: on some laptops
the noise cancelling for calls also mutes the game's music while a
recorder keeps the microphone open. If the sound is worse than before,
set Settings > Sound to "Classic Windows".


Save games
----------
Both versions use the same save files. Names are only translated on
the screen; the files keep the Japanese ones.

Officers created in the English version have names in Latin letters:
a family name of up to 8 and a given name of up to 9. Type them with the
mouse or the keyboard (Enter = OK, Esc = cancel). The Japanese version
can use these officers too, but shows the family name only.


Uninstalling
------------
Run San4WPK_EN_Patcher.exe, press Uninstall, and clear the Launch
Options in Steam. By hand: delete San4WPK_EN_Launcher.exe,
San4WPK_EN_Launcher.ini, README_EN.txt and the English folder.

The titles "Semifinal" and "Final" are drawn with the font Almendra Bold,
Copyright (c) 2011-2012 Ana Sanfelippo, SIL Open Font License 1.1.
