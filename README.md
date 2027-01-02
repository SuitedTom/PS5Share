# PS5Share

A PS5 payload that shares your screenshots and clips to your phone or PC over your home network. For jailbroken PS5, firmware **14.42**.

PS5Share is a modified version of [ProsperoGallery](https://github.com/AmineWallah/ProsperoGallery), updated for firmware 14.2x+.

## Features

- Web gallery for PC and phone: opens with your latest capture, then a wall of captures for each day
- Screenshots, Videos and Games pages, and a page for each game with its own icon
- Full-screen viewer: swipe or arrow keys, zoom (pinch, double tap or wheel), details (I key) and a strip of the captures around it
- Adds a **PS5Share** icon to the Media tab that shows a QR code and address
- **Browse on this PS5** button to view captures on the console itself
- View and download JPG, PNG, MP4 and WebM
- HDR (`.jxr`) screenshots shown as JPG, with the HDR original available to download
- Own video player with 10-second skip, speed, loop and full screen (K, J, L, M, F keys)
- Dark theme with gold accents

## Usage

1. Jailbreak your PS5 (ElNino works through firmware 14.42) and load an ELF loader.
2. Download `PS5Share.elf` from [Releases](https://github.com/SuitedTom/PS5Share/releases).
3. Send it to the ELF loader (port `9021`):
   ```sh
   nc -q0 <PS5_IP> 9021 < PS5Share.elf
   ```
   If your `nc` doesn't accept `-q0`, use `-N` or `-w 1`.
4. Wait for the "PS5Share running" notification.
5. Open **PS5Share** in the Media tab and scan the QR code, or go to `http://<PS5_IP>:1337` in a browser on the same network.

PS5Share runs until the console restarts, so send it again after each jailbreak. Sending it while it is already running replaces the running copy. To update, send the newer `PS5Share.elf`.

**Note:** there is no password. Anyone on your network can view and download your captures while PS5Share is running.

## Building

Needs the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), `make` and `xxd`.

```sh
git clone https://github.com/SuitedTom/PS5Share.git
cd PS5Share
export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
make ps5                       # builds PS5Share.elf
make send PS5_HOST=<PS5_IP>    # sends it to the ELF loader
```

### Firmware 14.2x and newer

If nothing happens after sending (no notification), your SDK's release-ZIP `crt1.o` is likely affected by [sdk#96](https://github.com/ps5-payload-dev/sdk/issues/96). Rebuild it (needs `clang-18` and `lld-18`), once per SDK install:

```sh
make fix-crt1
make clean ps5
```

Release builds are not affected.

### GitHub Actions

Run **Build PS5Share (PS5 14.42)** from the Actions tab. It builds the SDK from source and publishes `PS5Share.elf` to Releases, as a pre-release unless the release box is ticked.

### Testing on PC

```sh
make
./server
```

Open `http://localhost:1337`. Put captures in `test_folder` using the PS5 layout, with each capture's `.dat` file (game name is read from it):

```
test_folder/user/av_contents/photo/NPXS40087/<TitleID>/<folder>/<capture>.jpg
test_folder/user/av_contents/video/NPXS40087/<TitleID>/<folder>/<capture>.mp4
test_folder/user/appmeta/<TitleID>/icon0.png          (the game's icon, if you have it)
```

## License and credits

GPL-3.0. Based on [ProsperoGallery by AmineWallah](https://github.com/AmineWallah/ProsperoGallery). See [NOTICE](NOTICE) and [CREDITS.md](CREDITS.md).
