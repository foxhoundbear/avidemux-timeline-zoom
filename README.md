# avidemux-timeline-zoom

Personal build of Avidemux 2.8.1 for macOS (Intel), based on the exact source of
the official build `220209_588c8f3e649`, with:

- **Timeline zoom**: `=`/`+` zoom in, `-` zoom out, `\` whole video,
  Option+scroll over the timeline.
- **5-keyframe skip**: Cmd+Up / Cmd+Down jump 5 keyframes (instead of 1 minute).

GitHub Actions (`.github/workflows/build-macos.yml`) builds only the main
executable against Qt 6.2.2 and rewrites its library paths so it drops into the
official app as `Avidemux_2.8.1.app/Contents/MacOS/Avidemux2.8`.

Upstream: https://github.com/mean00/avidemux2 (GPL-2.0).
