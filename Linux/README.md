# Linux check

Run inside Linux on the phone (Debian, postmarketOS, ...):

```sh
sh kunzite-check.sh
```

Read-only. It checks which hardware nodes exist (display, touch, USB, Wi-Fi, Bluetooth, audio, cameras, modem, GPU, storage, battery, sensors) and writes `kunzite-report.md` with a ready table. `✅` means the node exists, not a full functional test. Send the report back to update [Status.md](../Status.md).
