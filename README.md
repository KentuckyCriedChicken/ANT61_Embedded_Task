# ANT61 FEAS-001 · Two-board UART experiment

Two simulated ESP32-S3-DevKitC-1 boards exchange newline-delimited messages. The experiment tests whether a simple request and response can cross a simulated UART link before development of the final protocol.

| Path | Purpose |
| --- | --- |
| `board_a/` | Independent ESP-IDF application that sends PING and counts replies |
| `board_b/` | Independent ESP-IDF application that checks incoming lines and replies with PONG |
| `diagram.json`, `wokwi.toml` | Circuit wiring, firmware assignments and separate debug terminals |
| [FEAS-001 test report](documentation/FEAS-001_Test_Report.md) | Acceptance criteria, evidence and verification status |

Both boards use UART1 at 115200 baud, 8 data bits, no parity, one stop bit and no flow control. Each GPIO17 TX connects to the other board's GPIO18 RX. The boards share ground. ESP-IDF logs use the UART0 console.

## Build

Open an activated ESP-IDF 6.1 terminal at the repository root. Each application selects ESP32-S3 in its own CMake file. Run both commands from the root:

```powershell
idf.py -C board_a build
idf.py -C board_b build
```

Each build produces a `build/flasher_args.json` manifest, bootloader, partition table, application image and ELF in its board folder. The pre-existing root firmware scaffold is separate from this experiment.

## Run and capture evidence

1. Open the **repository root** in VS Code with Wokwi for VS Code 5.0.0 or later enabled. Build both applications first.
2. Press F1 and run **Wokwi: Start Simulator**. If asked to select a configuration, choose the root `wokwi.toml`. Keep the simulator tab visible.
3. In the Terminal panel, select **Wokwi Terminal: board_a** and **Wokwi Terminal: board_b**. To capture the consoles externally, the corresponding RFC2217 servers use localhost ports 4000 and 4001.
4. Allow about 22 seconds of simulated time. On A, look for `TX PING` followed by `RX PONG` about every two seconds. On B, look for `RX PING` followed by `TX PONG`. A waits up to one second for each reply. Every failure clears the streak.
5. Save both terminal excerpts covering the same run. Confirm ten successive replies ending at `streak=10` or higher, with a constant failure counter throughout those ten exchanges. Record the run and evidence in the test report.

For a timestamped 45-second capture, run the following in the activated ESP-IDF shell while Wokwi is running. The script uses the pySerial package supplied with ESP-IDF. Inspect both streams for the criteria above.

```powershell
python documentation/capture_uart.py | Tee-Object -FilePath documentation/FEAS-001_uart.log
```

**Limitations.** This test covers simulation only. Multi-board execution requires the VS Code extension. The browser simulator and Wokwi CLI run only the first board. [Wokwi FAQ](https://docs.wokwi.com/faq#how-do-i-use-multiple-microcontrollers-in-a-single-project)
