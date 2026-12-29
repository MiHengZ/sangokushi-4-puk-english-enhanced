# RTK IV with Power Up Kit - English patch: technical notes

## State
English Enhanced Patch 1.0 (29 Dec 2026) = 2.0 test 28 + credit in the About window + patcher. The chapters below are the log of the test builds, oldest first.
Not translated on purpose: title logo, opening credits of the film, ruler characters on flags; "startup_line" in LOGO.S4 is never shown by the game.

## Decisions
- Translate from the Japanese. Wall of Fire (1996) is a reference for lettering and layout only, not for wording.
- Koei English terms, starting from the RTK6 glossary. Names family first, spellings from the RTK12/RTK6 patches.
- Kept as they are: title logo, the opening credits (first screens of San4_op.wmv), ruler characters on the map flags.
- Windows may be widened and rearranged; use the game's own frames and patterns.
- Buttons that look alike share one clean blank base, same lettering, same press shift.
- Own pixel font (never ship Koei's ANKFONT). Letters with natural widths.
- Interface keeps its own size at every map zoom (to be tried early).
- No mod files in the Steam Cloud folder. Names translated when drawn, so saves stay usable in both versions.

## Folders
- tools/    s4lib.py (formats), extract_*.py, gaiji.py, make_glossary.py
- dumps/    extracted Japanese text and lettering (Koei material: never publish)
- tr/       officer_names.tsv, place_names.tsv; translations go here
- glossary/ terms.tsv -> RTK4_glossary.xlsx (review file)

## Formats
- LS11 archives (MESSAGE, PREMSG, GRAPH, MAINCG...): ls11_unpack/ls11_pack, round trip verified. The game has no "stored" mode.
- NPK016 pictures: 0x30 header (w,h at +12), palette 16 x 0GRB, data = flag bytes LSB first; 4-pixel groups, 4 planes. Decoder 0x48D9F8.
- Icons: 32x32, 3 planes (B,R,G) interleaved per 8 pixels, 0x180 bytes. Captions: separate 32x16, 2 planes, 0x80 bytes,
  drawn over the lower half (0x413B57), so the picture itself never needs editing. The 13 main icons have the caption painted in.
- Offsets: GRAPH +0 icons, +0x1C80 OK, +0x1DE8 Cancel, +0x1F98 funds, +0x2574 seasons, +0x2E74 67 captions; HEGRP +0x300 31 battle captions.
- FONT.S4: 92 custom characters, codes EB9F.. (tools/gaiji.py).

## Messages (script interpreter 0x48BB62)
- id = block*1000 + number. MESSAGE.S4 38 blocks / 1,710 entries (blocks 24-33: 454 biographies, block 34: 31 item texts), PREMSG.S4 99.
- {if ..}text{end}: first true branch wins; {switch $15#n}: random pick of n; {call id} inserts, {jump id} continues there.
- $1/$2/$3 = persons. .02 .. abilities, .07 status, .11 age, .12 officer number, .2b female, .2c male, .2e emperor, .64 name, .30.xx value of his city.
- Entries 0-93 are pronouns and verb endings chosen by age, sex and character. English: write whole sentences instead, keep pronouns only.
- Limits: 253 characters per finished message (0x48BC7E); block 0 max 5,839 bytes in the work buffer (0x48BB10) -> move the buffer if English grows.

## Program text
- dumps/exe_strings.tsv: va, kind (code / table / inline), refs = every place that uses it. 'fragment' = ends in %s that receives a verb ending.
- Text printer 0x426D16: one character at a time, +8 px; glyphs come from GDI (MS Gothic 16) through 0x432B80 -> one place for the new font.
- Officer/city records: 62 and 37 bytes, name 6 bytes + reading; translate in the name getters (0x403C56 officer, 0x4C81B5 city, 0x4C982B title).

## Manual
- The game folder has the official manual, San4WPK.pdf: command lists on pages 8 (strategy) and 14 (battle). Check terms there first.

## Step 2 (2.0 test 1, 24 Dec 2026)
- Build: `tools/make_font.py`, `tools/build_data.py OUT/San4_EN.dat`, then `source/build.sh` (mingw, src/ddraw.c includes english.h and layout.h).
- Lists (officers, cities, rulers): widths 0x4E7C68 / 0x4E7AB0 / 0x4E7A78, headings drawn by `list_head`. Name columns are 104 wide, 136 when long (Nobunaga) names are loaded. In the menus outside the map a list is at most 592 high and centred; on the map it fills the view.
- Extra officer sets: NBDATA.SUI (Water Margin), NBDATA.NOB (Nobunaga): 117 records, data 24 bytes each, then 38-byte name records. Loaded into officers 284-400.
- Names wider than 78 pixels show the given name alone in small fields (`short_name`, `given_name`; four titles keep their first word); given-only codes follow the table names / created officers +163.
- Save slots: the 18-byte header holds the ruler's name; `save_name` writes the Japanese one, `slot_text` shows the English one. A game loaded and saved again in English is byte-identical.
- Left for later: in-game System settings (0x4EB118, class 0x47B3C3), Duel Mode, Sound Mode, About window, list cell words (status, action, task).

## 2.0 test 2: map and windows as two pictures (24 Dec 2026)
- On the strategy map the game draws the map on BACK (0x579A60) and the windows on WINS (0x579A64, clear colour 0x10). `s_blt` skips the game's own merge; `take_map` / `take_windows` copy only what changed and `finish` puts scaled map, windows (g_us percent) and the dragged piece (g_sp) together. `two()` tells whether this applies.
- The game's "screen" (0x57828C/0x577E84) is the window layer; the map has its own size (0x533F80/0x537EB8). `set_screen` changes the first, `map_size` the second. Menus: `menu_size`; Create Officers: 640x480 (`plain_size`), shown in the middle.
- Outside the map always set g_sw/g_sh after `set_screen`, or the shown part keeps the old size.
- Lists: `strip_begin` / `strip_rows` / `strip_glide` draw the rows into one long strip and slide it. Entry points: `list_wheel` (wheel), `bar_drag` (0x49F55B, sliders), `list_scroll` (0x4754C6, arrows and page areas), `column_drag` (lower slider, whole columns). g_lists = open lists, removed in `list_end` (0x474FA8).
- Texts with a % given to the game must be writable (0x426293 puts a 0 over the % for a moment): never `const`.
- Always check `ret N` before calling a game function: a wrong number of stack arguments crashes later, somewhere else. `crash_note` writes address and stack to the log.
- Left for step 5: names on the duel screen do not fit their plates; Army window headings.

## 2.0 test 3: battles as two pictures (25 Dec 2026)
- Battles draw through callback 0x41FA10 (`battle()`): ground + weather on BACK, units, header, frame and windows on WINS (clear colour 0), box position 0x532738/0x53273C, 640x400 (648x408 with its frame).
- `take_battle` makes the two pictures (g_two = 2): the battlefield alone (what lies behind a window is kept in `open_window`, 0x413D45, plus `take_ground`) and the windows at `g_us`. The game keeps its own window positions; `battle_windows` / `along` give each window its place on the display, g_put holds the dragged ones, `battle_point` turns the mouse position back.
- F8 in battles: `next_box`, ini "Battle". `box_part` moves the box up when the windows need the room below it.
- Koei bug fixed: the attack menu (0x43F764) did not add the position of the battlefield (`unit_place`).
- The information panel must stand on multiples of 16 (both ways): the game restores the picture behind windows in steps of 16, otherwise its frame gets lost (`limit_panel`).
- W A S D in lists: `list_key`; `list_on_top` finds the list, also the one built into the army window. The wheel is vertical only (on purpose).
- Not tested yet: sieges, battles on water.

## 2.0 test 4: strategy map, commands, lists (25 Dec 2026)
- Map: `map_names` puts ground (tr/map_fill.bin, made by tools/map_fill.c + map_fill.py + map_labels.py) over the painted city names and draws the English ones.
- Buttons: tr/icons.tsv + font/small.txt -> tools/make_icons.py GAME_DIR -> tr/icons.bin. Kinds main, cap, small, battle, season, button (OK/Cancel/Funds), panel (labels of the investment panel, file id 3, drawn on the window by `invest_labels`).
- Sentences are put together from pieces in Japanese order. `format_text` (0x426293) knows %1$s ... (piece number) and %1$L (small first letter). build_data.py checks number and kind of the pieces. tools/add_strings.py adds strings the extraction left out.
- The Japanese endings (4E0E18-4E0EB8) are only "?" and "." in English: a question must be written as one.
- Text + 0x4158F0 puts "Is this all right?" under it, so the text must be a statement.
- Own drawing in layout.h: city_info, war_info, officer_info, page_head/civil/army/gold (city panel), info_map_button + hover_ruler (Info map). Some game functions return only a byte: & 255.
- A number drawn exactly where the text before it ended loses its padding: start it elsewhere.
- Army window 0x45Dxxx: heading positions patched, short troop names in an own table. Line above the battlefield 0x44Cxxx: positions patched.
- battle_windows: a message that would lie under the row of buttons goes beside it.
- war_info was checked with made-up numbers only.

## 2.0 test 5: messages, duels, editors, ending (25 Dec 2026)
- Messages (tr/messages_en.tsv, 1,676 of them; the rest are Japanese helper texts English does not use). They sit in an own buffer (g_msg), the length limit is 600. No line breaks in the English text except blocks 5, 6, 36 and P0-P14: `msg_text` (0x48BB62) capitalises sentence starts and wraps when the message is shown. Width and number of lines per id: `g_msg_box`.
- tools/check_messages.py compares conditions, jumps, names and lengths with the Japanese.
- `balloon` (0x4851C9): a speech balloon wider than its window is broken again.
- `place_window` (0x4159AE): windows start at multiples of 8, otherwise their right edge stays behind (the "border line" on city walls).
- Duel screen: `duel`, `duel_name`, `duel_plates`, `duel_picture`, `card_*`; scale `duel_scale`, F8 = `next_duel`, ini "Duel".
- Table of the matches that settle a battle: `vs_*` (0x45926B), 336 wide.
- `g_end`: 640x400 scenes (ending, Sound Mode) fill the screen; reset in set_screen, main_menu, map_open.
- Ending: officers roll past (`roll_*`, 0x48E40E), last picture "THE END" (tools/make_end.py -> src/end.h, drawn by `end_picture`; colours 0x10 + n).
- Officer/city/portrait editors: `layout_editors`; Sound Mode: `sound_*`; biography plate: `bio_plate`; About window: `about`.
- 0x424380, 0x42662D and 0x424348 are cdecl; formats must be writable (see above).
- Test build: compile with -DMSGTEST. /tmp/msgtest dumps every message; /tmp/call "ADDR n" calls a function (0x111 items, 0x112 prisoner, 0x113 ending, 0x114 matches, 0x115 About, 0x116 balloons); /tmp/month runs scenes at the start of the next month. Never ship it.
- Launcher source: launcher/ (settings for F8: Interface, Battle, Duel).
- 2.0 test 6: `zoom_in` (ddraw.c) stretches the zoom into the city before a battle (callback 0x41F8BA), the only stretched picture in the game; keeps the shape of the view, at least 30 ms per step.
- 2.0 test 7: ini "Messages" (say) and "SkipDragons" (`dragons_*`, `h_timeGetTime` in ddraw.c: after a click the clock runs ahead for 0x49B048-0x49B6E1), both in the launcher.
- 2.0 test 8: Duel Mode laid out again (`t_*`, `layout_tournament` in layout.h): cards, teams, tree, winners, 126 pixels per name; tree of teams 48 pixels further right. 0x4E7944 is copied in pieces, so it is replaced in place. Painted titles before semifinals/final: tools/make_titles.py -> src/titles.h (Almendra Bold, OFL, in font/). Test build: the file /tmp/fast makes duels end at once.
- 2.0 test 9: map bars labelled with small words (`stat` in tr/icons.tsv -> src/stats.h, `stat_which`/`stat_label` in english.h: Trps/Train/Mor., Gold/Food/Loy., Off./Free/Capt); map names wider than the bar gap shift left (not Hongnong, bars on both sides); buttons "Off."; "Return to Main Menu"; main menu has a sixth entry "Quit Game" (`g_mm`, own Yes/No, then the end of 0x4cc757; Koei logo 3 s instead of 42 s, only there).
- 2.0 test 10: marker on city names (0x42206f: 委 delegated 0xfe20 "Del.", 戦 unfinished battle 0xfe40 "War", glyphs in SWAPFILE.S4) is a plate beside the name (`mark_plate`). Battles: key colour of the window picture is 0, not 0x10 (black of the buttons); a window lying on another one keeps its place on it (`battle_windows`). "Name" (0x4886f1 -> `rank_enter`): letters by mouse or keyboard, up to 7; 5-7 letters are packed into the 5 bytes at officer record +8 (`rank_pack`, 5th byte not 0 = packed). Army window: Type 48 wide, Men 28. Battle day for tests: byte 0x579E80. Not tried: such a save in the Japanese version.
- 2.0 test 11: unit window in battles (0x46a620, size 0x46a470) 240 instead of 208 wide, name buttons 80, Cancel 46.
- 2.0 test 12: duel words (0x44fc10) restored only 272 x 64 behind the balloon, so the top of a balloon of three lines stayed: `duel_say` keeps 352 x 84; messages 9000-9026 and 15000-15999 are broken into two lines at most (widest 290).
- 2.0 test 13: name columns sort by the English alphabet (0x473988 compared the Japanese readings -> `name_after`); plates show the given name of long names instead of the family name.
- 2.0 test 14: city columns sort by the alphabet too (sort keys 0x476694 officers col 1, 0x475a88 rulers col 1, 0x475f65 cities col 0 -> `city_key`, set in the vtables 0x4d6818 / 0x4d6710 / 0x4d67c0).
- 2.0 test 15: province column of the city list alphabetical too (`province_key`).
- 2.0 test 16: 武力 is "Strength"/"STR" (was War). Talks with an envoy (0x4bd62e): duel scale as far as 640 x 480 fits (`g_talks`, `talk_scale`), terms right-aligned (`talk_terms`), city window centred. Crashes also go to English\San4Crash.log, which is kept. One crash was reported after accepting Sun Quan's alliance (221, Liu Bei): not reproduced (600 offers, build flag ALLYTEST, ally.sh/liu.sh).

## 2.0 test 17: Direct3D output (28 Dec 2026)
- Why: the Steam overlay and Nvidia's recorder attach to Direct3D's Present. The original (DirectDraw + GDI) and our GDI BitBlt never call it, so only desktop capture worked. Steam also wants full pictures at a steady rate.
- src/output.h: everything is drawn into one canvas (memory DC, `out_dc`), changed parts are noted (`out_touch`), `out_flip` uploads them to a texture and presents it with Direct3D 9, about 60 times a second. All on the presenting thread; `out_stop` (WM_DESTROY) ends it before the window goes.
- Drawing code must use `out_dc` / `out_release` / `out_touch`, never GetDC(g_wnd) directly. Exception: the film's own window (`g_movie`), where Direct3D pauses.
- Direct3D=0 in San4FullMap.ini or launcher Settings > Graphics output = GDI. Falls back by itself (see the log).
- The log names the graphics card and says whether the Steam overlay and Nvidia capture were loaded in the game.
- The launcher is built for x86 now, like the game.
- Test: tools/output_test.c feeds the real drawing code with made-up pictures (no game needed, base address 0x10000000); Direct3D and GDI screenshots were identical in 15 steps. Not testable there: Steam, Nvidia, a real game session.

## 2.0 test 18: Direct3D 11 and Steam's overlay (28 Dec 2026)
- Test 17 on the real PC: Direct3D 9 ran, but neither overlay worked. Two separate causes, both found in logs:
- Nvidia (C:\ProgramData\NVIDIA Corporation\ShadowPlay\CaptureCore.log): "isGame: 0", "Not a game, not initialising!", no driver profile. The same for the original San4, 5, 9, 10 and 12. RTK8 Remake also starts as isGame 0 without a profile and is accepted once "bIFlip = 1" (pictures go straight to the display): "Added new app in Slot {1}: game[1]". That needs a flip-model swap chain that fills the screen -> src/output11.h (Direct3D 11, FLIP_DISCARD). Expected to need full screen.
- Steam (Steam\logs\gameoverlay_renderer.txt): the overlay is put into the launcher, not into the game that the launcher starts -> `steam_overlay` loads GameOverlayRenderer.dll from Steam's folder before the window is made.
- Order: Direct3D 11, then 9, then GDI. Direct3D=1 / 2 / 0 in the ini. Once a flip-model picture was shown the window cannot go back to GDI: a film in its own window (`g_movie`, only when our player fails) would stay hidden.
- The log now says how the pictures reach the display ("directly" is what Nvidia needs).
- Test 18 on the real PC (28 Dec 2026): Steam overlay works, Nvidia records the game in full screen.

## 2.0 test 19: own sound output (28 Dec 2026)
- Why: while Nvidia records with microphone access allowed, the game's sound breaks up and other programs stay clean (its microphone switch makes no difference; blocking the microphone in Windows cures it). The game uses MCI waveaudio (music) and waveOut (effects). That these old interfaces are the cause is a conclusion, to be confirmed by test 19.
- src/sound.h: MCI waveaudio and the six waveOut functions are answered here; one thread mixes and plays through WASAPI (shared, 90 ms ahead, category Media, "Pro Audio" priority, follows the default device). Sound=0 or a failed start = Windows as before.
- Films still play their sound through DirectShow.
- The log: "sound: WASAPI ...", "sound: gap" when the output ran dry, "music command ... unknown" for an MCI command that is not answered yet.
- Tests: tools/sound_test.c runs the same calls through Windows (0) and through sound.h (1) and prints what the game would see.

## 2.0 test 20: raw sound stream (28 Dec 2026)
- Test 19 on the real PC: still broken, but no "sound: gap", so the game delivers its sound. The old interfaces were not the cause.
- The recordings show the real fault: microphone blocked = music as in the bgm files (match 0.95, +1 dB); microphone allowed = mono, nothing above 8 kHz, music fading to silence within seconds. That is call processing (noise suppression) applied to playback.
- The WASAPI stream now asks for AUDCLNT_STREAMOPTIONS_RAW; SoundRaw=0 switches that off. The log names the device and lists the effects on our stream (IAudioEffectsManager, Windows 11) whenever they change.

## 2.0 test 21: raw sound for the films too (28 Dec 2026)
- Test 20 cured music and effects; films still played through DirectShow and were spoiled while Nvidia recorded.
- src/raw.h (same file in RTK4 and RTK9): before the main window is made, IAudioClient::Initialize in AudioSes.dll is replaced in the table of functions (own process only). Every shared playback stream first gets AUDCLNT_STREAMOPTIONS_RAW + category Media through IAudioClient2::SetClientProperties. DirectSound, waveOut and DirectShow should all end there on Windows; confirmed on the real PC on 28 Dec 2026 (films, music and effects stay clean while Nvidia records with microphone access allowed). If a raw stream is refused, that stream and all later ones are opened as before.
- Log: "raw sound ready (hr, number of tables)", then "sound stream N: ... raw" for each stream. No "sound stream" line while something plays = that sound does not pass IAudioClient::Initialize and needs another way (sample grabber + own mixer for DirectShow, own DirectSound for koeids.dll).

## 2.0 test 22: English intro film, settings section (28 Dec 2026)
- src/film_text.h: San4_op.wmv is played untouched; every decoded picture is corrected in `cb_buffer` before it is shown. No Koei video or picture data in the patch.
- Ground behind a text = the same spot of the film just before the text appears (`ft_patch`: take, from, to); lines with their fades in `ft_line`; the film's clock is checked against the first credit line (`T.shift`).
- Seven place names on the map: the Japanese pixels (bit masks in src/film_mask.h, made by tools/make_film_masks.py) are filled from neighbours; where Dong Zhuo or a portrait stands in front, nothing is drawn.
- Opening credits (with the Japanese genre line) and title logo stay Japanese (on purpose).
- src/font.h is now included by film_text.h, no longer by english.h.
- Launcher: Graphics and Sound moved to their own section "Graphics and sound output" (same ini keys).

## 2.0 test 23: Shift+F9 / Shift+F11 with Direct3D, film lines (28 Dec 2026)
- Report: both keys only worked with GDI. Direct3D alone is fine (tested in Wine); with Direct3D the game also loads Steam's overlay, which hooks the key functions and messages (likely cause, not proven here).
- `key_down` asks GetKeyState, GetAsyncKeyState and win32u!NtUserGetAsyncKeyState; `watch_keys` in the presenting thread notices the keys even when the message never arrives; `shift_key` counts each press once. Log: "Shift+F11 (message|watched; shift a b)" = how it was noticed and what the two ordinary functions said.
- Same fix is needed wherever the overlay code is copied to and Shift/Ctrl shortcuts are used (RTK9 ...).
- Film: a phrase that runs over two lines appears at once; lines now break at the end of a clause.

- Test 23 on the real PC (28 Dec 2026): both keys work with Direct3D 11 and the overlay loaded. The log says "message; shift 1 1", so the ordinary functions were right this time: the overlay as the cause is NOT confirmed. Keep all three ways.

## 2.0 test 24: English closing film (28 Dec 2026)
- `film_text_end` in src/film_text.h: San4_ed.wmv has eight captions (five at the bottom edge, three in a box). Nothing else in it is text.
- They stand on a darkened plate: the brightness of that spot tells when a caption is on, the ground is kept while it is off; the time only picks the text.
- Test without playing to the end: build with -DEDTEST and put a copy of San4_ed.wmv in place of San4_op.wmv (test folder only).

## 2.0 test 25: two music devices (28 Dec 2026)
- Report: after two rulers surrendered and a rest the game stood still for a while, then went on without music. Bug of our sound.h since test 19: the game keeps TWO MCI waveaudio devices open, 0x4da118 (background music, repeats through MM_MCINOTIFY) and 0x4da124 (event sounds, 0x401CA9), and waits in loops until the second one is silent (0x401CA9, 0x4B19FB). sound.h had one, with one number: an event sound closed the music, and the next piece looked like an event sound that never ends.
- Now `g_deck[6]`, numbers 0x5a5 and up. tools/sound_two_test.c checks it without a sound card (-DNULLSND = silent output that keeps time; also usable for the game itself).
- Not bugs: the ending needs all 43 cities (0x4C8F37), empty ones included; empty cities are taken with Military > Move, War only works on enemies. Tested through: surrender of two rulers, Move into the three empty cities, ending, closing film in English.

## 2.0 test 26: strip left by the defenders' window, dragons (28 Dec 2026)
- Report: after an attack by another ruler the right 8 pixels of the army window stayed on the map through the dragons. Cause: set_screen centred 0x57b240/244 exactly (848 wide: 104); the game's own sizes always give multiples of 16 and it wipes such windows in steps of 16. Now rounded down to 16; 0x57b648/64c follow (0, +40 as in the original).
- Dragons "broken" in the same report was NOT reproduced as such; the picture shows the first small balls. `dragons_load` (0x49acd6) now waits for a running event sound BEFORE the balls are on the map (the game waited in 0x401CA9 with them standing still) and forgets the places of an earlier battle.
- Test: 221, three rulers, rest until attacked, defend in the field, window size 2560x1600, Interface=300 (the window screen is 848 x 528 there).

## 2.0 test 27: dragons beyond the windows' area, room for the longest names (29 Dec 2026)
- Dragons stood still (sound went on) when Jianye attacked Xiapi: the game clips the changed area to 0x577e98, which has the size of the windows' picture (848 x 528 there), while the map on show is larger. Anything wholly to the right of or below that was never drawn. `clip_dirty` (0x431487) clips to the larger of the two; `dragons_gone` clears the same area. Every pair of cities out there was affected, with every output.
- Longest Three Kingdoms names in our font: Jinhuan Sanjie and Dailai Dongzhu 86 pixels, Mang Yachang 85, Gongsun Yuan 84. NAME_MAX is 86 now (78): only longer ones (Nobunaga officers, a few Water Margin ones) are shortened in small fields.
- Widened: army window 640 (576), name buttons 93; domestic window 288 (272), name plates 94, made from the painted picture itself (`invest_wide`, `invest_plate`); choice of rulers 104 per column (96), buttons 94, picture outside the map at least 928 wide (880); date box 160 (144); battle line: left part 208 (236), day and pictures closer; unit window in battles 256 (240), buttons 94; duel plates 88 (80); city panel: names have 88.
- Test: build with -DNAMETEST="\"Dailai Dongzhu\"" and every officer has that name.
- `add eax, imm8` is signed: the second deputy at 142 needed its own code (0x46a40a).

## 2.0 test 28: spacing of the ruler choice, army list without scrolling, Info map (29 Dec 2026)
- Choice of rulers: 112 per column (104), name buttons still 94, so a gap stays before the next ruler's colour, as in the original. Portraits stand in the middle above the buttons (8 further right: `choice_face`, 0x4a90fb, 0x4a9116, 0x4a9aa9). Picture outside the map at least 960 wide. `choice_wipe`: the pattern put back on empty places lines up with the background.
- Army window: `army_open` widens the list by 128 (160 with long Nobunaga names), so that all seven columns show. Only where the windows' picture is wide enough (0x57b240 >= 80, i.e. about 800); at 640 it stays as before, with a scroll bar. All places right of the list are moved at run time by the same amount (table `at`).
- Info map: buttons 56/66/56/100/56 wide; Events was 51 while "Good Harvest" takes 81. The painted boxes for colour and name are covered with the line's own pattern (`info_plain`); city, ruler and colour stand in the corner box (36 high). The same picture is used for choosing a city and a ruler: these are unchanged (`city_picture` resets `g_info_c`).

## 1.0 release (29 Dec 2026)
- launcher/San4WPK_EN_Patcher.cs: checks the SHA-256 of San4WPK.exe, copies the launcher and the English folder, makes English\San4WPK_EN.exe (exact copy, same date, as the launcher does). Nothing of Koei's is in the package.
- About window: credit line under Koei's copyright (`about` in src/english.h).
- Release package: San4WPK_EN_Enhanced_Patch_1.0.zip = patcher, launcher, README_EN.txt, English\ddraw.dll, English\San4_EN.dat, source\.
