# Free-form layout and file transfer rework

This fork replaces the fixed 5x3 computer grid with a free-moving, snap-based
layout (similar to ShareMouse) and adds Mouse Without Borders style file
transfer. Windows is the only supported platform for the new features.

## Goals

* Computers are placed anywhere on a canvas, drawn as their real monitor
  arrangement, and dragged as a group. Edges and centres snap to neighbours.
* Cursor transitions follow geometry: wherever two computers touch, the cursor
  crosses 1:1 along the shared span.
* Files dragged across an edge are dropped on the destination computer, and
  files copied with Ctrl+C can be pasted with Ctrl+V on another computer.
* Stock Deskflow clients keep working (no monitor shapes, no file transfer).

## Phases

### 1. Core layout model

A new `layout` section in the server config gives each computer a rectangle in
one shared coordinate space:

```
section: layout
	desk   = 0,0,1920,1080
	laptop = 1920,180,1440,900
end
```

When the config is loaded, `Config::applyLayout()` turns every pair of touching
rectangles into fractional links (the same links the `links` section produces),
so `Server` needs no changes for this phase. A config may contain `layout` or
`links`, not both. Rectangles may not overlap.

The rectangle sizes are the sizes the user saw when arranging the layout. If a
client's real resolution differs, the topology stays as designed and the
fractional mapping scales onto the real shape.

### 2. Monitor geometry over the wire

* Done: Deskflow Plus computers find each other without changing the protocol
  version, which stays at upstream's 1.8. The server adds a `DPLF` option with
  its feature bits to the options it sends every client (stock clients ignore
  unknown options) and a Deskflow Plus client answers with `DPLS`. Only then
  does either side use the new messages, so stock peers never see one.
* Done: `DMON`, the client's monitor rectangles, follows every `DINF` once the
  handshake is done (so also whenever displays change).
  `IComputer::getMonitors()` defaults to the whole shape; Windows enumerates
  real monitors. Stock clients are treated as one rectangle.
* Done: the server sends the GUI `computerShape=<name>|x,y,w,h;...` over the
  core IPC when a client connects and whenever its monitors change. The GUI
  saves them with the computer, so offline computers keep their last known
  shape. A computer that grows is anchored on whichever corner keeps it clear
  of its neighbours. The server's own monitors are read by the GUI directly.
* `layout` entries gain optional per-monitor rectangles. The server detects
  *exposed* monitor edges (edges inside the bounding box, e.g. a short monitor
  next to a tall one) using hook deltas when the cursor is pinned at a monitor
  edge, and links from those edges too.

### 3. GUI canvas

Done:

* `ComputerLayoutView` (a `QGraphicsView`) replaces the `ComputerSetupView`
  grid; `ComputerSetupModel` stays as the owner of the computer list.
* Each computer is drawn as its monitors, in its own colour from a fixed
  palette that works in light and dark themes (the server is always blue and
  marked "This computer"). Several monitors share a tinted outline, are
  numbered, and carry the name on the largest. It is dragged as one piece. Edges and
  centres snap to other computers within 12 screen pixels, a drop that overlaps
  another computer springs back, and the edges the cursor can cross are drawn
  in green, live while dragging.
* The view zooms to fit. Double click or the context menu edits a computer;
  Delete, the context menu, or dragging it off the canvas onto the trash removes
  it; dropping the new computer tile adds one where it lands.
* Each computer's layout rectangle and monitors are stored with its
  `internalConfig/screens` entry. Settings from before the canvas are converted
  once from the grid, pushing cells toward the server so its grid neighbours
  touch it; computers added later are placed touching the server.
* The server's own monitors come from `EnumDisplayMonitors` in the GUI. A
  client is 1920x1080 until it first connects and the server reports its shape.
* `ServerConfig` writes `section: layout` instead of `section: links`, leaving
  out (with a warning) any computer that overlaps one already written so the
  server still starts.

Both the core and the GUI are `QApplication`s, which Qt makes per-monitor DPI
aware on Windows, so monitor sizes from either are in the same real pixels.

### 4. File transfer (Windows)

Done:

* Transfer engine (`deskflow/FileTransfer`): files stream from disk as a header
  per file and 64 KB chunks, with at most 16 messages unacknowledged so file
  data never queues up in front of input. The receiver writes `.part` files and
  renames them when complete, never overwrites (it picks "name (2).ext"),
  enforces a size limit, and refuses relative paths that could leave its folder
  or that Windows would quietly rename.
* Messages `DFOF` offer, `DFRQ` request, `DFST` start (with the total size),
  `DFHD` header (a file, or an empty folder), `DFDT` data, `DFEN` end, `DFAK`
  ack, `DFCN` cancel and `DFPB` probe, used once the Plus handshake is done. Every file goes
  source -> server -> destination. Each computer's `TransferAgent` offers files
  and only ever sends its own offers, referenced by id, so the server can't ask
  a client for arbitrary paths. The server's `TransferRouter` only relays a
  message from the right end of a transfer.
* Copy/paste: copying files in Explorer offers them; copying anything else
  withdraws the offer. When the cursor enters another computer, the clipboard
  owner's files (up to the "Copied files limit" setting, 512 MB by default) are copied to `%TEMP%\Deskflow\Clipboard\...`
  there and put on its clipboard, marked as Deskflow's so the sync doesn't bounce
  them back.

* Drag across an edge: switching is normally blocked while a button is held.
  When a held button is pushed against an edge that leads somewhere, an almost
  invisible drop target is put under the cursor and the cursor nudged so the
  drag loop reports what it carries. Files are offered, the drag is ended on the
  drop target with a release of our own (it accepts nothing, so the source
  neither moves nor copies), and the cursor crosses with the button held.
  Releasing it on another computer drops the files into the Explorer folder or
  desktop under the cursor, otherwise into `Downloads\Deskflow`, which opens
  with them selected. Drags that start on a client use the `DFPB` probe message.

Verified live on one PC (server and client cores on loopback): copying three
items client to server, and dragging them server to client into the fallback
folder. Not yet verified live: dropping into an open Explorer folder or onto the
desktop, drags starting on a client, and two real machines.

Since then:

* Empty folders are copied, the copied files limit is a setting, and transfers
  report progress and errors to the GUI (status bar and tray notifications).
* A running server reloads its config (new `reloadConfig` core IPC command) when
  a client's reported monitors change the layout, and reported shapes survive
  the server settings dialog being saved.
* Drops onto a Windows 11 Explorer window go into its visible tab.
* Two-way control (feature bit 4, `DRIN` and `DRCP`). A Plus client watches its
  own physical mouse and keyboard with low-level hooks on a thread of its own
  (`deskflow/RemoteInput.h`, `win32/RemoteInputWindows.cpp`), ignoring injected
  input, so the server's control of it is unaffected. When its own mouse pushes
  against an edge of its desktop it sends an Edge; the server maps that to the
  neighbor, tells the client to capture, and switches there. While captured the
  client parks its cursor out of sight and sends moves, buttons, wheel and keys.
  The server plays buttons, wheel and keys back on itself with `SendInput`, so
  its own hooks forward them to the active computer with hotkeys working as
  usual; moves go to `onMouseMoveSecondary`, or move the server's cursor and go
  through `onMouseMovePrimary`, so no pointer acceleration is applied twice.
  Switching back into the source, the source disconnecting, or another client
  taking over ends the capture, and a release always follows its press so no
  key or button is left held on either side. Not yet tried on two machines.

Since the first two-machine test:

* The installed service runs the core as SYSTEM. Explorer can't drag onto a
  window owned by SYSTEM, and SYSTEM can't see the user's Explorer windows or
  folders, so dragging failed. The core now hands the user-facing parts (the
  drop target, finding the folder under the cursor, revealing files) to the
  GUI over core IPC (`deskflow/ipc/UserShell.h`, `common/ShellIntegration.h`);
  the GUI announces itself with `shellHelper` and its temp folder, which the
  clipboard inbox then uses.
* The server only crosses where the landing point is on a monitor of the
  destination (`Server::mapToNeighbor`), and the canvas draws green lines only
  where monitors of two computers meet.
* A Plus client's clipboard grab is accepted even with an old sequence number,
  since its own user copies things while the cursor is elsewhere; before, the
  grab was ignored and the client's clipboard overwritten on the next enter.
* The setup .exe has a box, ticked by default, to start the app when setup
  finishes. The MSI starts it through Explorer, so it runs as the user and not
  elevated.

Also from Mouse Without Borders:

* A client remembers the address each server name last connected at
  (`client/rememberedServers`, `deskflow/RememberedServers.h`) and, after the
  addresses typed in, tries it too, so it still reaches the server when the
  name doesn't resolve, as the first test's logs showed for minutes at a time.
* Crossing can be blocked within a number of pixels of any monitor's corner
  (`server/blockCorners`, `server/blockCornerSize`, option `DPMC`), checked in
  `Server::isSwitchOkay` and for a client's own mouse in
  `Server::startRemoteControl`. Deskflow's dead corners only cover the corners
  of each computer's outline, and are set per computer.

Copied and dragged folders are listed on a thread of their own
(`TransferAgent::Hooks::wake`, `TransferAgent::finishOffers`). Listing a large
folder took as long as it took on the thread that moves the mouse, freezing it.
The offer is sent once the listing is done, unless something newer was copied
meanwhile; a drag from the server only crosses once its files are listed, and
copied files offered after the cursor has moved on follow it
(`Server::receiveTransfer`).

Versions and releases:

* Deskflow Plus has its own version numbers from 1.0, from annotated tags
  named `plus-v<major>.<minor>.<patch>`; the fourth number counts the commits
  since the tag. A release is built at its tag (fourth number 0) and its files
  are named with three numbers; a test build has four and is published as a
  GitHub pre-release. The Deskflow release it's based on comes from Deskflow's
  own `v<version>` tags and shows in the About box. `git describe` only sees
  annotated tags, so make the tag with `git tag -a plus-v1.0.1 -m ...` and push
  it before building, rather than letting `gh release create` make one.
* The test builds before 1.0 were numbered 1.27.0.x. To install over them, the
  MSI allows downgrades (`deploy/windows/wix-template.wxs.in`, CPack's template
  with that one change), the setup .exe has a new upgrade code, and the MSI
  removes the old setup's entry in Apps (`RemoveTestBuilds`,
  `deploy/windows/wix-custom.cpp`).

Updates (`gui/Updater.h`, `common/UpdateRelease.h`):

* The app checks this fork's GitHub releases 30 seconds after it starts and
  once a day after (an hour after a failed check). Test builds are offered only
  with `gui/updateTestBuilds`, which is on by default when running one.
* A release is used when it has a setup named
  `deskflow-plus-files-<version>-win-x64-setup.exe` whose SHA-256 GitHub lists.
* The background service installs it (`apps/deskflow-daemon/DaemonUpdater.h`):
  the app only says which version, and the service fetches the release list
  from the URL it was built with, downloads the setup into the system's own
  profile, keeps it only if its size and SHA-256 match
  (`common/UpdateDownload.h`), and runs it with `/quiet LaunchAfterSetup=0`.
  Setup stops the service, so it leaves a note in
  `HKLM\SOFTWARE\Deskflow Plus`, and the new service starts the app for the
  signed in user. Without the service, the app runs setup with `runas`, and
  Windows asks for permission.
* `gui/updateMode` is ask, always or never; `gui/updateAskAfter` holds off
  asking for a week after Yes or No.

Since 1.0 also:

* Settings, logs and certificates are kept under Deskflow Plus's own name, and
  the programs talk to each other under names of their own
  (`deskflow-plus-daemon`, `-core`, `-gui`), so Deskflow and Deskflow Plus
  don't share anything but the network port. The first run copies what was
  kept with Deskflow's before (`common/SettingsMigration.h`): the service the
  system settings and the user settings it starts the core with, the app the
  user's settings, state, certificates and trusted computers.
* A server answers clients looking for it over UDP on its own port number
  (`common/Discovery.h`), and **Find...** on a client lists the answers.
* Between Plus computers keep alives go every second (feature 16), so a lost
  connection is noticed after 3 seconds; the server times their round trips
  and warns in the status bar when three in a row take 100 ms or more.
* A client's own mouse pushed against an edge with the left button held looks
  for a file drag, offers the files, and crosses keeping the button held
  (`kEdgeCarryingDrag`, `setCapture(..., keepButtons)`), so letting go drops
  them on the computer the cursor is on, through `Server::finishFileDrag`.
* **Help → Save Logs for a Bug Report...** saves the app's log, the end of the
  service's log and the settings in one file.

Since the second two-machine test:

* A cursor crossing from a client lands at the edge of the next computer
  rather than as far inside it as the last move overshot, as Mouse Without
  Borders does (`Server::mapToNeighbor`).
* When a client's own mouse crosses, its cursor is parked at the middle of its
  monitor. Moves Windows worked out before the park still measured from the
  edge, and measured from the park they read as a jump of half the monitor's
  width; they're now measured from where the cursor was until the first move
  from the park arrives (`RemoteInputWindows.cpp`). Mouse Without Borders
  likewise ignores the first move after a switch.
* Clipboard data between Plus computers is compressed (feature 8,
  `deskflow/ClipboardCompression.h`), and the clipboard limit applies to the
  compressed size. Copied screenshots are raw bitmaps, so a 1089x914 one
  (3.9 MB) went over the default 3 MB limit and was never sent; a full
  2560x1440 screenshot compresses to about 0.4 MB.

Starting with Windows:

* The service already started the core at boot with the last settings, so a
  client reconnects at the login screen. The GUI, which dragging needs, now
  starts at sign-in too: `gui/startOnLogin` (on by default for an installed
  copy) keeps an entry under the user's `Run` key, made by
  `gui/LoginStartup.h` each time the GUI starts so it follows the app if it
  moves. The entry passes `--background`, which starts in the tray, and the
  GUI then starts the core if it was running when it last quit
  (`gui/startCoreWithGui`). Uninstalling removes the entry for the user who
  uninstalls (`RemoveLoginStartup` in `wix-patch.xml.in`).

Still to do:

* Crossing between individual monitors rather than each computer's outline.
