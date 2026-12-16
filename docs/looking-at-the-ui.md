# Looking at the web pages and the simulator

How a change to what the clock shows is checked by looking at it rather than by asking
someone to: the two web pages driven by Playwright, and the window of the simulator
screenshotted.

## The two web pages

`web/app.html` — the **panel**, served at `/` — and `web/index.html` — the **console**, at
`/console` — are what a clock hands out to a browser, and unlike the wx window below they can
be **driven**: clicks, typing and file pickers all work. The dev
container ships Playwright with its own Chromium for that — `apt` on this base offers only a
snap stub, which does not run in a container. It is headless, so none of the display
plumbing the next section works around applies here.

```bash
# Playwright from the tool environment, at uv.lock's version; its browser is the image's
uv run python shot.py
```

They need the firmware behind them, and **the simulator is it**: `./build/host/bin/Wordclock`
answers `http://localhost:8080/` — the panel at `/`, the console at `/console`, `/commands`,
`/display`, the web socket and an honest `/update` that installs nothing. It is started the
way the section below starts the window, `( ... &)` inside the call, and killed with
`pkill -x Wordclock`; the same X11 rules apply, because it is the same binary.

Four things have to line up, and each fails as a timeout that says nothing:

1. **Never wait for `networkidle`.** Both pages hold a web socket open, so neither ever goes
   idle and `page.goto` dies at its 30 s timeout. Use `wait_until="load"`, then wait for
   `#plate:not([hidden])` on the panel or `#panel:not([hidden])` on the console: that selector
   appearing *is* `/display` having answered. The very first load after the server starts can
   miss even a 20 s wait on that selector and every load after it be instant — retry once
   before reading anything into it, the way the MIT-SHM error below is retried.
2. **The header reads "connected"**, so a wait for the absence of "connecting" matches it and
   never fires. Wait on the plate, or on `.lit` inside it for the first frame off the socket.
3. **Waiting for the plate is not waiting for the values.** The letters come from `/display`
   and every field from the catalog and then a round of answers over the socket, so a script
   that reads a slider a second after the plate appeared reads its unfilled default — 128 for
   a range, black for a colour. Two seconds is enough here; better still, wait for the field
   to hold something.
4. **Give it a real width.** The panel is a two-column desktop layout above 960 px and one
   column below, the console above 800, and the phone case is the one they exist for — 390 px
   is worth checking before 1280.

```python
page = browser.new_page(viewport={"width": 390, "height": 900}, color_scheme="dark")
page.goto(URL, wait_until="load")
page.wait_for_selector("#plate:not([hidden])", timeout=20000)   # "#panel" on the console
page.wait_for_timeout(2000)                                     # the answers, see 4 above
page.screenshot(path="shot.png", full_page=True)
```

Two things it is good for beyond a screenshot. **Measuring**, which is how the layout bugs
were found rather than by looking: `scrollWidth > clientWidth` per element finds what
overflows its card, and a page that scrolls sideways at 390 px is a bug however good it
looks. And **behaviour that needs input** — `set_input_files` on the update panel's picker
plus a click on Install exercises the whole upload, both answers included.

The first of them runs on every pull request: `make web`, which is `tools/web_smoke.py
build/host/bin/Wordclock`, starts the simulator under `xvfb-run` — no window on anybody's desktop, no
sandbox to disable — and checks both pages at 390 and 1280 px for console errors, sideways scrolling and a command
answered. Run it before reaching for a script of your own; write one for what it does not
check.

What none of them shows is **the colour that went to the strip**. Both pages take only
*whether* a pixel is lit from the frame — the bytes arrive already dimmed, and a word at low
brightness would be a dark grey on a dark ground — and the wx window renders brightness as a
grey level and drops the hue. The panel does paint its plate in a hue, but that hue is the
*setting* it read back from command 2 and not the frame, so it says what the clock was told
rather than what it sent. A colour is therefore still checked by reading the bytes in a test.

Two screenshot artefacts worth knowing: `full_page=True` renders a `position: sticky`
element at its scrolled position, so the clock panel appears halfway down the image on a
desktop width — it is not misplaced. And an enormous full-page image is downscaled to
illegibility on the way into a reply; shoot the viewport, or a single element with
`locator.screenshot()`, when something has to be read.

## Screenshotting the simulator

A layout change can be checked directly instead of asking someone to look. The tools
(`imagemagick`, `xdotool`, `x11-utils`) are in the dev container. Four things have to
line up, and each one leaves an empty window list or an empty call behind when it does
not — none of them says what went wrong:

1. **Disable the tool sandbox** for the call. Inside the sandbox a GUI process started
   from the shell is invisible to `xdotool`/`import`, which still connect to the real X
   server and report only the compositor's own windows — so it looks like the app never
   opened a window. A pure X11 client such as `display` behaves the same way, which is
   the quickest way to confirm the sandbox is what is in the way.
2. **`GDK_BACKEND=x11`.** The WSLg variants set `WAYLAND_DISPLAY`, so GTK renders to
   Wayland by default and no X11 tool can see the window.
3. **Start the app inside the same call**, as `(cmd &)`. A separate background call, or
   `setsid`/`nohup`/`disown`, gets killed with exit 144.
4. **Kill it with `pkill -x Wordclock`, never `pkill -f 'bin/Wordclock'`.** `-f` matches
   whole command lines, and the calling shell's own command line contains the pattern —
   so the shell kills itself, the call ends at exit 144, and everything after the `pkill`
   silently never runs. That also looks like the app never opened a window when the
   `pkill` sits at the start of the call.

```bash
(GDK_BACKEND=x11 ./build/host/bin/Wordclock > run.log 2>&1 &) && sleep 6
WIN=$(xdotool search --name "Wordclock Pixels" | head -1)
# Guard the empty case: `import -window ""` waits for the user to click a window and
# takes the call into its timeout instead of failing.
if [ -n "$WIN" ]; then
    import -window "$WIN" shot.png
    xdotool getwindowgeometry "$WIN"  # window size, useful for layout checks
else
    cat run.log                       # an X error here means the app died, not that it is hidden
fi
pkill -x Wordclock
```

Then read `shot.png`. Two limits: the window pops up on the user's real desktop, so keep
the runs short and kill the process afterwards; and **nothing in the window can be driven
synthetically** — Weston's X11 window manager sets no `_NET_ACTIVE_WINDOW`, so
`windowactivate`, key mnemonics and `xdotool click` all do nothing. Not only menus:
clicking a plain `wxButton` at its computed screen position does not open the dialog it
owns either, which is worth knowing before spending a run finding out. Anything that is
not on screen the moment the window opens has to be checked by hand.

An X error in `run.log` — `BadAccess ... MIT-SHM` in particular — is worth a plain retry
before it is taken as evidence against the change under test. It also comes out of a
wedged X connection, for instance after an earlier `import` was left waiting for a click,
and then disappears on the next run. Build the previous commit into a second directory and
run that to tell the two apart.
