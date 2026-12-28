# PS4 Boot Linux Launcher

A minimal, **headless** 1-click PS4 homebrew app (`LNXL00001`) that boots Linux via GoldHEN's local BinLoader server (`127.0.0.1:9090`) — no PC and no `Payload Guest` required.

## Why

GUI payload launchers initialize `SceVideoOut` / `SceGnmDriver` and keep them active while running a payload. For Linux `kexec` payloads, that can cause hangs or blue-screen crashes. This launcher skips graphics initialization completely:

1. Reads `/data/payloads/Linux-EndeavourOS-1GB.bin` if present; otherwise falls back to the bundled `/app0/assets/payload.bin`.
2. Opens a TCP socket to `127.0.0.1:9090` with `SO_SNDTIMEO = 5s` and sends the payload in a blocking loop (handling `EINTR`), then calls `shutdown(fd, SHUT_WR)` and `close(fd)`.
3. Displays a PS4 system notification (`Booting EndeavourOS Linux...` or an actionable error message if BinLoader is disabled).
4. Waits briefly (`3s` on success, `1–2s` on error) and exits cleanly via `sceSystemServiceLoadExec("exit", NULL)`.

## Status

- Compiles cleanly with `-Wall -Wextra -Wpedantic -Werror` using OpenOrbis PS4 Toolchain `v0.5.4` (`clang` + `ld.lld`).
- Built FPKG (`IV0000-LNXL00001_00-BOOTLINUX0000000.pkg`, `6,619,136` bytes) passes `PkgTool.Core pkg_validate` (all hashes and signatures `[OK]`).
- **Hardware-verified** on PS4 CUH-1116 (FW 11.00) with GoldHEN BinLoader Server enabled (PC-free launch from XMB).

## Requirements

- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) (`v0.5.4` tested) with `OO_PS4_TOOLCHAIN` set.
- `clang`, `ld.lld`, and `make`.
- `DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1` (handled by `Makefile`) and OpenSSL 1.1 (`libssl.so.1.1` / `libcrypto.so.1.1`) for `PkgTool.Core`.
  - On rolling distros that only ship OpenSSL 3/4 (e.g. Arch/CachyOS), place `libssl.so.1.1` and `libcrypto.so.1.1` in `$(abspath $(OO_PS4_TOOLCHAIN)/../../libssl11)` or override `PKGTOOL_ENV`.

## External Files Required to Build

These binaries are intentionally excluded from git:

- `sce_module/libc.prx` and `sce_module/libSceFios2.prx` — copy from `$OO_PS4_TOOLCHAIN/samples/hello_world/sce_module/`.
- `sce_sys/about/right.sprx` — copy from the OpenOrbis toolchain sample assets.
- `assets/payload.bin` *(optional fallback)* — your FW-matching PS4 Linux loader binary (e.g. `payload-1100-1gb.bin`).

## Build

```bash
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain
make
```

Output: `IV0000-LNXL00001_00-BOOTLINUX0000000.pkg`

## Install & Use (PS4)

1. Copy `IV0000-LNXL00001_00-BOOTLINUX0000000.pkg` to `/data/pkg/` (or a USB drive).
2. Install it via **GoldHEN → Package Installer**.
3. Ensure **GoldHEN → Settings → BinLoader Server** (port `9090`) is enabled.
4. Launch **Boot Linux** from the PS4 home screen.

To use a different payload filename, change `PRIMARY_PAYLOAD_PATH` in `src/main.c` and rebuild (or place your payload at `/data/payloads/Linux-EndeavourOS-1GB.bin`).

## License

MIT — see [LICENSE](LICENSE).
