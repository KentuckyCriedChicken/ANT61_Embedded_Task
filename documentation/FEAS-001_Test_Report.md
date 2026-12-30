# FEAS-001 · ESP32-S3 UART feasibility

**Outcome on 2026-12-23:** Both ESP32-S3 applications compiled. The attempted Wokwi launch yielded no serial evidence. The ten-transaction acceptance criterion remains open.

**Objective.** Demonstrate that two independent ESP-IDF images can exchange ten consecutive newline-delimited PING/PONG transactions over UART1 in one Wokwi circuit.

## Environment and procedure

Windows x64, VS Code 1.149.0, Espressif VS Code extension 2.3.0, Wokwi for VS Code 5.0.1, ESP-IDF v6.1, Xtensa GCC 15.2.0, CMake 4.0.3, Ninja 1.12.1, Python 3.14.7 and pySerial 3.5. The builds used the installed Espressif SDK and tools.

1. Checked Wokwi's multi-board configuration rules and the S3 board pin definitions. Configured two ordered MCU entries and crossed GPIO17/18 with common ground.
2. Ran `idf.py -C board_a build` and `idf.py -C board_b build`. Checked both ELF paths and every file referenced by each flash manifest. Parsed the TOML and diagram and verified matching board order.
3. Opened the project in VS Code, attempted **Wokwi: Start Simulator**, and tried to connect to the configured RFC2217 console. See the [README](../README.md#run-and-capture-evidence) for the interactive procedure and capture command.

## Acceptance results

| # | Expected | Status | Actual evidence |
| --- | --- | --- | --- |
| 1 | Both S3 applications compile | Pass | Both builds exited successfully and produced the images below. |
| 2 | Both MCUs execute their own images | Blocked | Distinct images and assignments verified. Neither board's console was captured. |
| 3 | A transmits PING | Not run | No observed A transaction. |
| 4 | B receives PING and transmits PONG | Not run | No observed B transaction. |
| 5 | A validates the returned PONG | Not run | No observed reply or counter increment. |
| 6 | Ten consecutive successful transactions | Not run | No measured streak. |
| 7 | Results and limitations documented | Pass | Build excerpts and the capture error are recorded below. |
| 8 | Experiment reproducible end to end | Blocked | Build and launch instructions supplied. Repeatable simulation remains unverified. |

## Actual build and capture evidence

Selected terminal output from the two builds:

```text
board_a.bin binary size 0x2b580 bytes. Smallest app partition is 0x100000 bytes. 0xd4a80 bytes (83%) free.
Project build complete. To flash, run:

board_b.bin binary size 0x2b190 bytes. Smallest app partition is 0x100000 bytes. 0xd4e70 bytes (83%) free.
Project build complete. To flash, run:
```

| Artifact | Board A | Board B |
| --- | ---: | ---: |
| Application binary, bytes | 177536 | 176528 |
| ELF, bytes | 3482904 | 3481856 |

Actual output from the capture attempt:

```text
UART capture stopped: Could not open port rfc2217://localhost:4000: [WinError 10061] No connection could be made because the target machine actively refused it
```

## Problems and retest

- **SDK activation.** PowerShell script execution policy blocked the installed activation script. An initial manual setup omitted `ESP_IDF_VERSION`. Setting that variable and using the installed v6.1 Python environment and tool paths restored the build command.
- **Compiler subprocesses.** Sandbox execution denied Windows subprocess pipe creation. Both builds passed when rerun with permission outside the sandbox.
- **Runtime capture.** The first RFC2217 endpoint refused the connection both inside and outside the sandbox. The capture stopped before opening Board B. The assessment window showed the source editor after the launch attempt. The underlying reason the simulator did not expose its console is unconfirmed.

The [workspace screenshot after the launch attempt](FEAS-001_launch.png) shows the editor. A second launch attempt through a temporary VS Code extension test window produced no runner output.

## References

- [Wokwi multi-board configuration and per-board terminals](https://docs.wokwi.com/vscode/project-config#multiple-boards)
- [Wokwi ESP-IDF firmware manifests](https://docs.wokwi.com/vscode/esp-idf)
- [Wokwi ESP32-S3-DevKitC-1 pin definitions](https://github.com/wokwi/wokwi-boards/blob/main/boards/esp32-s3-devkitc-1/board.json)
- [Espressif ESP32-S3 UART driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/uart.html)

**AI assistance disclosure.** OpenAI Codex inspected the local toolchain and official Wokwi sources, wrote the C applications, build files, circuit, simulator configuration, capture script and documentation, ran both builds, verified artifacts and attempted simulator launch and serial capture. Runtime communication and physical hardware operation remain unverified.
