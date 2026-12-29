# PS5Share

View your PS5 screenshots and clips from any device on your network — jailbroken PS5, firmware **14.42**.

PS5Share is a modified build of [ProsperoGallery](https://github.com/AmineWallah/ProsperoGallery), updated to run on firmware 14.2x+.

## What PS5Share Does

- Serves your screenshots and clips as a browsable web gallery, grouped by day and filterable by game or media type
- Adds a **PS5Share** icon to the Media tab that opens a QR code for quick phone access
- Converts HDR (`.jxr`) screenshots to JPG on the fly so they display in any browser, while still offering the original HDR file for download
- Supports JPG, PNG and JXR screenshots, and MP4/WebM clips
- Browse directly on the console itself via **Browse on this PS5**, no phone or PC needed

## Setup & Usage

1. Jailbreak your PS5 (ElNino works through firmware 14.42), then load an ELF loader.
2. Send `PS5Share.elf` to the ELF loader, which listens on port `9021`:
   ```sh
   nc -q0 <PS5_IP> 9021 < PS5Share.elf
   ```
   (If your `nc` doesn't accept `-q0`, use `-N` or `-w 1`.)
3. The console shows "Gallery starting...", then "Gallery running" with the gallery's address. Scan the QR code from the **PS5Share** icon in the Media tab, or type the address into any browser on the same network.
4. Browse captures by day, filter by game or media type, and select **Download** to save one to your device.

The payload stays running until the console restarts, so it needs to be reloaded after each jailbreak. Sending it again while it's already running replaces the running copy.

## Updates

Download the latest `PS5Share.elf` from [Releases](https://github.com/SuitedTom/PS5Share/releases/latest) and send it to the ELF loader (port `9021`).

## Building

**You need:**
- The [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), with `PS5_PAYLOAD_SDK` pointing at it
- `make` and `xxd`

```sh
git clone https://github.com/SuitedTom/PS5Share.git
cd PS5Share

export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk   # fish: set -gx PS5_PAYLOAD_SDK /opt/ps5-payload-sdk

make ps5                          # builds PS5Share.elf
make send PS5_HOST=<PS5_IP>       # builds it and sends it to the ELF loader
```

### Firmware 14.2x and newer (e.g. 14.42)

If the payload doesn't even print "Gallery starting..." (no notification, nothing happens), your SDK's release-ZIP
`crt1.o` is almost certainly affected by [ps5-payload-dev/sdk#96](https://github.com/ps5-payload-dev/sdk/issues/96):
it's built with clang-22, and its `__kernel_init` fails to locate kernel offsets on firmware 14.2x+, so the runtime
linker never resolves the payload's imports and it crashes before `main()`. Rebuild it from SDK source with clang-18
(needs `clang-18`/`lld-18`) and relink:

```sh
make fix-crt1                     # rebuilds crt1.o with clang-18, installs it into PS5_PAYLOAD_SDK
make clean ps5                    # relink against the fixed crt1.o
make send PS5_HOST=<PS5_IP>
```

This only needs to be done once per SDK install, not per project. The release workflow below builds the SDK from
source for exactly this reason, so release builds aren't affected.

### Testing on PC

`make` on its own builds a PC version of the server (`./server`), serving captures from
`./test_folder/user/av_contents` in place of the console:

```sh
make
./server
```

Then open `http://localhost:1337`. Copy some captures into `test_folder`, keeping the PS5's folder layout:

```
test_folder/user/av_contents/photo/NPXS40087/<TitleID>/<folder>/<capture>.jpg
test_folder/user/av_contents/video/NPXS40087/<TitleID>/<folder>/<capture>.mp4
```

Include the `.dat` file next to each capture, since that is where the game's name is read from.

Or run the **Build PS5Share (PS5 14.42)** GitHub Actions workflow, which builds against a fresh clang-18 SDK and
publishes straight to [Releases](https://github.com/SuitedTom/PS5Share/releases).

## License & Attribution

GPL-3.0. PS5Share is a **modified version** based on
[ProsperoGallery by AmineWallah](https://github.com/AmineWallah/ProsperoGallery). See [NOTICE](NOTICE) and
[CREDITS.md](CREDITS.md).
