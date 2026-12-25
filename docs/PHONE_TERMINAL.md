# Phone Terminal

Runs commands on the CIC from a browser: scan the QR code on the CIC screen, type a command, read, copy or stop the
output, download a file. **Early version, not yet tested in a car.**

## How it works
`apps/telefon/termsrv.c` is a small web server inside `cicapps`. It runs only while the app is open. It does not know how
the data travels: `base/net.h` hides that, so another path can be added without touching the server or the page.

| Path | State |
|---|---|
| CIC's own network over the ENET cable (OBD) | built in; reachability from the car's gateway to be confirmed |
| Wi-Fi stick (RTL8821CU, TP-Link Archer T2UB Nano) | not supported yet, see below |

**Wi-Fi stick:** the CIC has no driver for it. bmw-cic-mmi brings its own driver and network stack inside the CarPlay
plugin, uses the stick exclusively and accepts exactly one device, the iPhone. A second program cannot use the stick at the
same time. Running both in parallel needs a small relay inside the CarPlay plugin that hands port 8480 to this server.

## Security
- 64-bit key in the QR code, valid once and for 3 minutes; locked after 5 wrong keys. Then an HttpOnly cookie.
- Requests from other web pages are refused (Origin and Host checks); the page loads nothing from the internet.
- One command at a time, at most 30 seconds and 60 KB of output. Stop also ends its child processes.
- Commands touching the flash, HmiMain, coding, remounting or a restart are refused. This prevents accidents; it is not a
  security boundary, a shell can always work around it.
- HTTP is not encrypted, and commands run with the rights of the stick script. Use it only on your own cable or network.
- Parked only.

## Try it on a PC
`make out/pc/termsim && out/pc/termsim 8480` prints the address. It listens on 127.0.0.1 only, and the commands run on
that PC. Tests: `tests/test_phone.py`.
