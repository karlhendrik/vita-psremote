# PS Remote Play (vita-psremote)

A personal build of [VitaRPS5](https://github.com/mauricio-gg/vitaki-vitarps5) for the PS Vita.
It is upstream VitaRPS5 plus a few small changes, kept as separate commits on top of an upstream
release tag so each new upstream release can be picked up with one command.

Unofficial. Not made by or affiliated with Sony Interactive Entertainment. "PlayStation", "PS5"
and "PS Remote Play" are trademarks of Sony Interactive Entertainment; the name is used here
only to describe what the app does.

## What is different from upstream

| Commit | Change | Upstream candidate |
|---|---|---|
| fix(chiaki): null-check the display sink | The PS5 says "can't display this content" (e.g. Netflix) and the stream crashed on a NULL callback. Now the call is skipped when no sink is set. | Yes, 3 lines |
| fix(video): detect hooked SceAvcodecUser stubs | Another app's taiHEN plugin (VitaOS's reAvPlayer) can leave a jump in the shared decoder stubs after it exits; the first public decoder call then crashes (C2-12828-1) at 540p/720p. The stubs are checked and the Internal entry points are used instead. | Yes |
| feat(input): announce a DualSense to a PS5 | Sets `enable_dualsense` for PS5 hosts, so games that require a DualSense start. | Yes, 1 line |
| perf(video): Internal decoder path at 540p | Screen-sized streams use the Internal decoder entry points, which return a picture after 2 frames instead of 4 (35 ms vs 102 ms measured on a PCH-1104). `ux0:data/vita-chiaki/public_decoder.on` switches it off. | Maybe, needs upstream measurements |
| perf(video): pace decoding at 60 fps | The decode thread waits (at most 12 ms) for the screen to take the previous picture, so pictures are not overwritten unseen. Skipped while a backlog is queued. `ux0:data/vita-chiaki/pace.off` switches it off. | Maybe |
| debug(input): log touch-made inputs | One log line whenever the set of touch- or combo-made buttons changes. Read only. | No (local diagnostics) |
| feat: auto-connect on start | When the app runs under any title id other than upstream's `VRPS50001`, it confirms the paired console once on Home: a console in rest mode is woken, then streamed. Hold L or Circle while Home appears to cancel. Gives up after 25 s. `ux0:data/vita-chiaki/autoconnect.txt` with `off` turns it off; with `wake` the app only wakes the console and stays on Home. | No (behaviour choice) |
| feat(ui): "Wake only" option | Options (Triangle) on a console in rest mode offers "Wake only": sends the wake packet with the stored pairing and stays on Home. This replaces the separate PS5 Wake app. | Maybe |
| chore: PS Remote Play identity | Title "PS Remote Play", title id `KARL00006`, own LiveArea art. Installs next to upstream VitaRPS5 and shares its settings and pairing (`ux0:data/vita-chiaki/`). | No |
| fix(video): re-report dropped frames after 50 ms | One lost frame used to freeze the picture for 0.5-1 s: every later frame needs the one before, so all are dropped until the console hears about it, and that report waited out a 500 ms cooldown. Frames the receiver drops itself are now re-reported after 50 ms. `ux0:data/vita-chiaki/fastreport.off` switches it off. | Yes, with their A/B |
| perf(net): TCP_NODELAY on the control socket | Control messages go out at once. No effect on stream latency (that is UDP). | Yes, small |
| feat(input): rear-touch misclick filter | A rear touch counts only where it started, after 60 ms down, and never if it started at the panel edge or on the centre line; a palm sliding on is cancelled. Settings in `ux0:data/vita-chiaki/rear_touch.txt` (`filter=off`, `hold_ms`, `edge_px`, `center_px`, `travel_px`). | Maybe |
| feat(input): `buttons.txt` button map | `ux0:data/vita-chiaki/buttons.txt` maps Vita inputs to DualSense outputs (`L = l2`, `rear_col2 = l1`, ...). Written with the recommended layout on first stream; `enabled = no` falls back to the preset. | Maybe |
| feat(log): `sessions.log` | One line per stream in `ux0:data/vita-chiaki/sessions.log`: fps shown and arrived, low seconds, freezes, loss counts, latency, rear-filter counts. Written after the stream by a background thread; works with logging off. | Maybe |
| tools: updater, release workflow, these docs | `tools/psremote-update.sh`, `.github/workflows/psremote_release.yml`, this file. | No |

Waking a PS5 in rest mode was already in upstream: Confirm on a console in rest mode wakes it
and starts the stream when it is up. The "Wake only" row adds the PS5 Wake app's one job (wake,
do not stream) to the same screen.

## Build

Needs Docker and git. The build runs in upstream's Docker image (`vitaki-fork-dev`, built from
the repo's `Dockerfile` on first use).

```sh
git clone https://github.com/karlhendrik/vita-psremote.git
cd vita-psremote
./tools/psremote-update.sh --build
```

Output: `dist/PSRemotePlay-<version>-psremote-<sha>.vpk` and the matching `eboot-….bin`.

## Update to a new upstream release

```sh
./tools/psremote-update.sh          # fetch upstream, rebase onto its newest vX.Y.Z tag, build
./tools/psremote-update.sh --push   # same, then push the rebased main to this fork
```

The old `main` is kept as a `backup/main-on-<old tag>-<date>` branch. If one of the commits no
longer applies, the script aborts the rebase (nothing changes) and names the commit to fix.
When upstream merges one of these fixes, drop the local commit during that rebase.

To update an installed copy without reinstalling: replace `ux0:app/KARL00006/eboot.bin` with the
built `eboot-….bin` (close the app first). Settings and pairing are not touched.

Release builds: push a tag such as `v4.2.2-psremote.1`; the workflow builds the VPK and attaches
it to a GitHub release.

## Credits

All of the streaming client is upstream's work: [VitaRPS5](https://github.com/mauricio-gg/vitaki-vitarps5)
by solidEm, based on Vitaki / [ywnico's vitaki-fork](https://github.com/ywnico/vitaki-fork),
[AAGaming's](https://github.com/AAGaming00) Chiaki Vita port and
[Chiaki](https://git.sr.ht/~thestr4ng3r/chiaki) by Florian Märkl. See the credits in
[README.md](README.md).

## License

AGPL-3.0, as upstream ([LICENSES/AGPL-3.0-only-OpenSSL.txt](LICENSES/AGPL-3.0-only-OpenSSL.txt)).
