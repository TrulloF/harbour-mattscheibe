# Mattscheibe

Live TV and the Mediatheken of the German public broadcasters on Sailfish OS (`harbour-mattscheibe`).

- Channel list with the current programme; live streams. Press and hold a channel to put it on top as a favourite.
- Search in the Mediatheken (via MediathekViewWeb), downloads, continue watching, bookmarks.
- Subtitles in the Mediathek and in live TV, volume boost, picture fill modes, swipe or double-tap to seek.
- Copy, move and delete downloads.

Playback uses libmpv with its own FFmpeg, the same libraries as the video player [Flimmer](https://github.com/TrulloF/harbour-flimmer). The user interface is German only.

## Build

Sailfish SDK, target `SailfishOS-5.2.0.23-aarch64`. Build Flimmer first in the same build engine: its `3rdparty/build-deps.sh` builds the libraries into `/home/mersdk/flimmer-deps/aarch64/prefix`, which Mattscheibe's package copies.

```
sfdk build
```

## License and credits

GPLv3 (see `LICENSE`).

- Channel list, stream addresses and programme information: [Zapp](https://github.com/mediathekview/zapp) and its backend (MIT).
- Mediathek search: [MediathekViewWeb](https://mediathekviewweb.de).
- Bundled libraries (mpv, FFmpeg, libass, dav1d, uchardet, libssh): see Flimmer's README; their license texts are installed to `/usr/share/harbour-mattscheibe/licenses`.

The programmes and logos belong to the broadcasters (ARD, ZDF and the regional broadcasters). This app is unofficial and not affiliated with them or with MediathekView.
