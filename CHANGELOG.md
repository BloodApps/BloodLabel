# Changelog

## 0.1.0 (not released yet)

The first version that installs like any other program.

### Added

- The logo moves: it puts itself together when the app starts, and turns while the mouse is on the name.
  With less motion it only rests.
- The versions of a song are roomier, each with a button to choose it, and the button on the song says
  how many there are.
- A member of a band can have a portrait, shown on their card.
- The buttons to edit, copy and let go of a band are signs.
- Several songs can be added to a release at once, from a dialog with a search.
- A download that is being prepared or runs can be stopped, at the ring of its row or in the choice of the format.
- Several songs can be ticked and moved to a band or deleted together.
- Bloody, the mascot, keeps you company: he rests above the player, gets out of the way of the mouse, dances to the music with waves of his own, says the comments of the song in a speech bubble and has hearts for eyes where you love it. The settings turn him off.
- A song can move to another band: "Move to band" in its menu.
- The page of a band has a field that searches its songs.
- The row of a song has a button with three dots for its menu: add a version or a link, references, featured artists, cover, details and delete. It takes the place of the bin and of the buttons below the versions.
- The row of a song shows the letter of the version to keep, also while its versions are shut.
- "Details" of a song: change its title, say who made the lyrics, music and voice, and keep the credits.
- Waves around the player move with the music. The settings have six kinds, one of them in the colours of the cover, and set how solid and how strong they are, or turn them off.
- The player floats over the page, which reaches down to the bottom of the window. The button on the page of a band is now called "New song".
- The player has a speaker: a press or M turns the sound off and on, and a fader above it, the wheel and the keys Up and Down set the volume. The volume is kept.
- After Suno has made a song, one button loads both versions into the app. Each download credit is still asked for first.
- The page of a new song shows a card for each version, to play it, rate it with stars, keep it or open it at Suno.
- Playing another version of the song in the player starts it at the same place, to compare two versions.
- The dialog for adding files shows each file's cover, to choose another picture or leave it out.
- Comments and hearts in the player: the line above the progress shows the comments of the song, and a comment or a heart can be set there, also for a whole part. Comments pop up when the song comes to them, and hearts rise where you love it. The eye in the player turns that down or off. The eye also changes the progress into the waveform of the song. C writes a comment where the song is, H sets a heart.
- "Words and sound" has "Voice" to pick who sings and "More settings" for the Suno model, weirdness and style strength.
- "Make 2 versions" in "Create music" asks Suno for the songs of a draft. The balance is shown and nothing is spent before the yes. The app waits for the versions in the background, also after a restart, and an order whose answer was lost can be checked without paying twice.
- In the lyrics of "Create music", parts in square brackets such as "[Chorus]" stand out. Typing "[" opens a window of suggestions at the caret, grouped into structure, vocals, instrumental and mood; typing narrows them, and Up, Down and Enter choose one.
- "Create music" on the page of a band starts a song from an idea: what it is about, its mood, who sings and who writes the lyrics, then title, lyrics, style and what to stay away from. It is saved as a draft that can be opened again. "Write the lyrics" asks the writer of the settings for them; for Claude, which costs money, only a second button sends.
- A song can have a cover: "Cover" in its menu takes a PNG or JPEG, and the list shows it on the button that plays the song.
- Further artists of a song: "Featured artists" in its menu adds them by name, or from the bands of the label, and the list shows "feat." behind the band. "Title and style" then offers a title with "feat." and a style mixed from the bands.
- Songs can be liked with the heart in their row, and the list of songs can show the liked ones only.
- A band can have its logo in the badge instead of the initials: "Choose a picture" in the form of the band takes a PNG or JPEG, and "Remove logo" takes it away again.
- A moment of a song can be marked with a comment. The speech bubble in the row of a song or a version opens its comments; pressing the time of one plays the song from there.
- The badge of a band can have its own colour: one of seven, or any other one typed as `#rrggbb`.
- Google Drive on Linux: connect it in Settings, and your label lies there too. BloodLabel compares both sides when it starts and when you press "Sync now". A label folder that was never synced is joined with Drive only when you press it. While it syncs, a bar shows how far it is and the button waits. Whoever already has a label in Drive can fetch it at the first start. What is deleted on one side goes to a bin on the other, not away for good. It needs the Google client file on the computer, see [docs/drive.md](docs/drive.md).
- The player floats as an island at the bottom, which rises in when a song starts. The name of the song in it leads to the song in the list, the name of the band to the band.
- While nothing plays, the island is small: the button, the song and the band. When a song plays it grows and shows the progress. The arrow at its end hides and shows the progress by hand; hiding it while a song plays is kept.
- The side bar folds to a narrow column of signs and unfolds again, with the button beside it in the window bar or with Ctrl+B. The choice is kept.
- A window menu, opened by the button at the top left or with F10: a search on top, the groups on the left and their entries on the right.
- Ctrl+Q closes the window.
- The Android test build can sign in to Suno, show the credits, look up links to songs and open their pages in the browser. Downloading and making songs are not in it yet.
- Settings show how many Suno credits are left, and a sign-in that you cancel says so.
- Singles, EPs and albums: the page of a band lists its releases, and a form puts the songs in order, by dragging or with the keyboard. A release gets a cover from a picture of your own. A deleted release goes to the trash, and its songs stay.

### Changed

- The page in the browser after a sign-in is the one of BloodTheme, with the record of BloodLabel.
- Buttons, fields, chips, tags and badges have a soft fill instead of a light frame.
- The window bar is higher, and the name in it is written with its red dot.
- A button that has the keyboard is filled instead of getting a frame around it. Text fields keep their frame.
- The pointer changes at the edge of the side bar, which can be dragged, and over text fields.
- The player gives the progress more room, in the middle of the island. The eye shows how comments come up, and the view, as options side by side. Comments and hearts can be removed from their open card, or with Delete on their sign. The bright edges in the player are gone.
- The side bar reaches the top of the window, and the name of the app stands in the middle at the top without the logo.
- The open side bar shows a sign before "Overview", "All songs", the trash and "Settings".
- An item of the side bar is one line, and the chosen one is filled and has no frame. What kind a band is
  shows on hover.
- The side bar can be dragged wider or narrower at its edge. Dragged shut, it folds.
- A name that is too long for the side bar fades out instead of ending in dots.
- On a computer the button for the window menu is at the top left, and the one for the side bar where the page begins.

### Fixed

- Linux: the program takes the libraries of the system, not older copies in `/usr/local/lib`.
- Signing in to Suno goes on after a connection that times out, and slow attempts no longer stretch the minute for it to several minutes.
- Phone: copying a text puts it on the clipboard; cutting no longer loses it.
- Without a speaker, the app asks the sound server for one twice a second, not again at every step while a song loads.
- A new window no longer shows an empty strip below the player.
- After a sign-in, the page in the browser says to go back to BloodLabel, and an answer that arrives just as the time runs out is no longer thrown away. Signing in to Suno also works when a phone had put the app to sleep and its network comes back only after a while.
- Every dialog has a cross at its top right, which closes it. With text in it the cross asks first, as Escape does.
- Linux: with its own window bar, the window has round corners, unless it fills the screen. On X11 this needs a compositor.
- Linux: with its own window bar, the pointer shows an arrow for resizing at the edges and corners of the window, and the corners are easier to hit.
- After pause or the end of a song, going on no longer leaves a short gap in the sound.
- An MP3 that was trimmed without encoding it again is no longer called damaged.
- A screen reader now says what is wrong in a form, such as a missing name.

### Changed

- BloodLabel reaches Suno, Google Drive and the writer with Blood's own TLS instead of the system's libcurl, which it no longer needs. It connects with TLS 1.3 only and cannot go through a proxy: `HTTPS_PROXY` is no longer read.
- On a very wide screen the pages stand in the middle instead of against the side bar.
- The logo and the name at the head of the window are larger.
- On a computer BloodLabel draws its own window bar instead of the title bar of the system: the side bar reaches the top of the window with the name of the app, and the window buttons are at the top right. On macOS the buttons of the system stay.
- The name of the app stands beside its logo, a record with a drop.
- Every version of a song keeps its own sound file, so choosing another version removes nothing and needs no new download. New versions from your own files get a random id. A library from before opens as it is.
- Menus come out of their button and fade away again, and switches and lists move with the times of the theme. With less motion, everything changes at once.
- A new page fades in, all colours fade when you choose another theme or switch to light, and dialogs leave faster than they came.
- BloodLabel is built with Blood 0.0.30. A notch of the mouse wheel scrolls further than before, and smoothly. On Linux with Wayland the window follows fractional scaling.
- BloodTheme 0.2.1: cards cast a shadow and fade in, their buttons are pills, a highlight glides through menus, and the player bar is a card like the others.
- The player bar is BloodTheme's music player. Play, pause, seeking, the states and the languages work as before.
- The calmer look of the new BloodTheme: nearly neutral surfaces, smaller text, buttons and corners, and the font Inter in all themes but X-ray.
- The Android test build asks for the permission to use the internet, and for nothing else. Suno and Drive are not on the phone yet.

### Added

- "References" in the menu of a song keeps tracks that the song should sound like: a copy of a sound file or an https link. A file plays in the app, a link opens in the browser. They are no versions, and a removed one is in the trash.
- "Suno link" adds a song, or one more version of a song, by its link at Suno, without a file. Two links pasted at once become two versions. A song that is only at Suno plays there, in the browser, and has its download button in the column of the format.
- A first version of an MCP server, `bloodlabel_mcp`, with which an AI assistant can make a song in FL Studio from one of your templates and render it. You still run each channel's notes in the piano roll with a key press. It was tried against a fake FL Studio only.
- A song with several versions opens and shuts in the list. Each version has its own letter, colour, source and day, plays its own file and can be kept, deleted and brought back. "Add a version" adds your own files to a song.
- A package for Arch Linux and CachyOS with a start menu entry and an icon. `./packaging/linux/package.sh --install` builds and installs it, `sudo pacman -R bloodlabel` removes it and leaves your label and settings in place, see [docs/install.md](docs/install.md).
- "Licences" in Settings of an installed app shows the licence notices of everything it is built from.
- A website for BloodLabel in English and German says what the app is, how far it is and how to build it.
- The genre of a band can be any text, with the old genres as suggestions. A band also has a main style that new songs start with. "Suggest one" lets Claude or a local model write it. With Claude it asks first, because that costs money.
- The roster can be searched by name, genre, words, voice, writing rules or a member. A page of a band or solo artist shows its bio, voice and writing rules, and has Edit, Copy and Drop. A copy keeps the words, members, colours and picture, without the songs.
- "Check for updates" in Settings and, when a new version is ready, "Restart" there and in the side bar. Both appear only when whoever starts the app names an updater.
- The side bar and Settings show which version of the app is running: the commit it was built from and its date.
- Songs can be deleted with the bin in their row and bands with "Drop band" on their page. Both go to the trash, with Undo right after. The page Trash restores them or deletes them for good, after a question. Nothing is deleted at Suno.
- "Edit band" on the page of a band changes its name, its genre and the words about it.
- The page of a band shows its line-up as cards with story and voice. You can add a member and edit one: name, what they do, and for singers female or male vocals, a tone and a few words about the voice.
- Sound files can be dragged onto the window, on Wayland and X11. They open the same dialog as "Add files".
- "Add files" on the page with all songs takes WAV, MP3, FLAC, AIFF, OGG and Opus files of your own as new songs. Title, band and cover come from the file where it says them, and title, band and whether it is your own file or from FL Studio can be changed before adding. The files are copied, the originals stay as they are. A file that cannot be added is named with the reason.
- A page with all songs of all bands. Each row shows what the song was made with (Suno, FL Studio or your own file), its format, length and size, and plays it. You can search by title or band and filter by source, format, band, status and missing sound. The page of a band has the same rows.
- Songs from Suno have a link to their page at Suno, and a download button while their sound is not on this computer. The download shows how far it is and can be tried again. It saves a WAV, and before a download that costs a credit the app asks, offers WAV or MP3 and says how many credits are left. Nothing is downloaded by itself.
- At the first start and in Settings you can choose Claude with your own key, or a model on this computer, to write the lyrics. The key is kept in your keyring and can be removed again. Only addresses of this computer are accepted for a local model.
- A first start in three steps (label folder, Suno, who writes the lyrics), where Suno can be skipped, and a Settings page with Suno sign-in and sign-out, LANDR (off), theme, less motion, language and the label folder. Your choices are kept in your config folder.
- The app has its look and its first pages: a roster with a card for each band, a page for each band, and a player bar. New bands are signed in a dialog and stored in your music folder. Everything works with the keyboard, in English and German. Closing the window asks before a half-written band is lost, and songs that cannot be read are counted in a message.
- On a computer with two graphics chips, the window uses the strong one.
- The package `scene`, which draws lit 3D scenes in the window, and an example with an invented record that is turned with the mouse or the keyboard. Without a usable graphics driver it shows a still picture.
- The package `writer`, which suggests artists, lyrics and style prompts through the Claude API or a model on this computer. Nothing in the app writes lyrics yet.
- The package `drive`, which signs in with Google, connects Google Drive, keeps a folder `BloodLabel` there and sends and fetches files. Broken transfers go on where they stopped. Nothing in the app uses it yet.
- The package `flstudio`, which starts FL Studio on Linux with a copy of a project, sets tempo, patterns, channels, mixer and plugins in it, and saves and closes it. It was tried with FL Studio 26.2.3 on Wine 11.23. It can also prepare the notes of a channel for the piano roll, which you then run there with a key press; that part was not tried with FL Studio yet. A saved copy can be rendered to a WAV file, whose length and loudness are measured. The app does not use the package yet.
- `check.sh`, which type-checks, lints, tests and opens the window on hidden X11 and Wayland desktops.
- The page in the browser after the Suno sign-in looks like BloodLabel, dark or light, in German and English.
