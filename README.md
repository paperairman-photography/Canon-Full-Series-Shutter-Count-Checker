# Canon Shutter Count for Windows

A single-file Windows app that reads the shutter count of a Canon EOS camera over USB. No installer, extra software or driver change.

> **Status: experimental.** The app compiles but only has had preliminary testing. Use it at your own risk and please report your results.

## Download and run

1. Download `ShutterCount.exe` from the Releases page.
2. Connect the camera by USB and switch it on.
3. Turn the camera's Wi-Fi off, disable auto power-off and close EOS Utility.
4. Double-click the app. The result appears in a pop-up. Choose **Retry** to read again.

The app is not code-signed, so Windows SmartScreen may warn you. If you trust the download, choose **More info**, then **Run anyway**.

## Camera support

| Camera | Expected result |
|---|---|
| Older EOS bodies(Exact count): 5D Mark II and 650D |
| Newer EOS bodies(Mechanical and total counts, each within a range of 1,000): EOS R |
| PowerShot compacts(untested may not work): very old EOS bodies and some other models |

## Troubleshooting

- **No Canon camera found:** check the cable and that the camera is on. If you replaced the camera's driver with Zadig, uninstall that driver in Device Manager and reconnect.
- **Camera refused the request or could not be opened:** close other camera software, turn Wi-Fi off and restart the camera.
- **Camera freezes:** switch it off and on. If it stays frozen, remove and refit the battery.
- **No shutter count reported:** your model may not be supported. Please open an issue.

## How it works

The app uses the Windows Portable Devices (WPD) MTP extension commands to send Canon EOS requests through the standard Windows driver. It reads property `0xD1AC` (older bodies) or `0xD167` (newer bodies). It does not write to the memory card. It temporarily enables the camera's event reporting and turns it off when finished.

## Build from source

With MinGW-w64 (only needed by developers):

```
x86_64-w64-mingw32-g++ -O2 -s -static -municode -mwindows ShutterCount_v4.cpp -o ShutterCount_v4.exe -lole32 -luuid
```

## Reporting results

Open an issue with your camera model, firmware version, Windows version and the exact pop-up message. A comparison with another shutter count tool is very helpful.

## Credits

The protocol approach follows work published by:

- [canon-shutter-wpd](https://github.com/mkov-dev/canon-shutter-wpd)
- [RCount Desktop](https://github.com/WhiteAvocad0/rcount)
- [libgphoto2](https://github.com/gphoto/libgphoto2)

## Disclaimer

This project is not affiliated with or endorsed by Canon. It comes with no warranty.
