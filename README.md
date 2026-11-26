# Linux Systems Programming: Summative Projects
A collection of low-level systems programming projects covering ELF binary reverse engineering, x86-64 assembly, native Python C extensions, POSIX multithreading with synchronization, and concurrent TCP socket programming on Linux.

## Table of Contents
1. [Overview](#1-overview)
2. [Repository Structure](#2-repository-structure)
3. [Requirements and Setup](#3-requirements-and-setup)
4. [Quick Reference](#4-quick-reference)
5. [Project 1: Investigating and Reverse Engineering an ELF Executable](#5-project-1-investigating-and-reverse-engineering-an-elf-executable)
6. [Project 2: Assembly-Based Sensor Data Validation](#6-project-2-assembly-based-sensor-data-validation)
7. [Project 3: Python C Extension for IoT Sensor Data](#7-project-3-python-c-extension-for-iot-sensor-data)
8. [Project 4: Multithreaded Library Book Reservation System](#8-project-4-multithreaded-library-book-reservation-system)
9. [Project 5: Concurrent TCP University Event Registration](#9-project-5-concurrent-tcp-university-event-registration)
10. [Troubleshooting](#10-troubleshooting)

## 1. Overview

| Project | Topic | Language / Tools | Key Concepts |
| :--- | :--- | :--- | :--- |
| **1** | ELF binary analysis & reverse engineering | C (`readelf`, `objdump`, `strace`, `gdb`) | ELF headers/sections, PLT/GOT dynamic linking, syscalls, stack/heap/global memory |
| **2** | Sensor data validation and statistics | x86-64 NASM | Raw syscalls, file I/O, memory traversal, numeric parsing |
| **3** | IoT sensor filtering and analysis | C + Python | Python C API, reference counting, input validation, `-O2` optimization |
| **4** | Library book reservation | C (`pthreads`) | Producer-consumer, mutex, condition variables, circular buffer |
| **5** | University event registration | C (`pthreads`) | TCP sockets, authentication, concurrency, race-condition prevention |

All commands in this document were tested on **Ubuntu 24.04 (x86-64)** with **NASM 2.15.05**, **GCC**, **GNU ld**, **GDB**, **strace**, and **Python 3.12**. The projects are Linux-only (use WSL2 on Windows).


## 2. Repository Structure

```text
linux_programming_summative/
├── README.md
├── project1_reverse_engineering/
│   ├── program.c
│   ├── program
│   ├── program_debug
│   └── analysis_report.md
├── project2_assembly/
│   ├── sensor_stats.asm
│   ├── sensor_readings.txt
│   └── execution_evidence.txt
├── project3_c_extension/
│   ├── sensor_processor.c
│   ├── setup.py
│   ├── test_sensor_processor.py
│   └── test_output.txt
├── project4_library_reservation/
│   └── library_reservation.c
└── project5_tcp_registration/
    ├── protocol.h  net_util.h  net_util.c  events.h  events.c
    ├── server.c  client.c
    └── run_demo.sh  demo_output.txt
```

Clone the repository:

```bash
git clone git@github.com:N-Iregi/linux_programming_summative.git
cd linux_programming_summative

```

---

## 3. Requirements and Setup
Install all required build, analysis, and runtime tools once:

```bash
sudo apt update
sudo apt install -y build-essential binutils gdb strace nasm python3 python3-dev python3-setuptools
```

| Tool | Needed For | Check With |
| --- | --- | --- |
| `gcc`, `strip` | Projects 1, 3, 4, 5 | `gcc --version` |
| `readelf`, `objdump` (`binutils`) | Project 1 | `readelf --version` |
| `strace`, `gdb` | Project 1 | `gdb --version` |
| `nasm`, `ld` | Project 2 | `nasm -v` |
| `python3`, `python3-dev`, `python3-setuptools` | Project 3 | `python3 --version` |
| `bash`, `seq`, `bc` | Project 5 demo script | Present on standard Linux systems |

---

## 4. Quick Reference

| Project | Compile | Run |
| --- | --- | --- |
| **1** | `gcc -Wall -O0 -fno-inline -o program program.c && strip program`<br>

<br>`gcc -Wall -O0 -g -fno-inline -o program_debug program.c` | `./program`<br>

<br>`strace ./program`<br>

<br>`gdb ./program_debug` |
| **2** | `nasm -f elf64 sensor_stats.asm -o sensor_stats.o && ld sensor_stats.o -o sensor_stats` | `./sensor_stats` |
| **3** | `python3 setup.py build_ext --inplace` | `python3 test_sensor_processor.py` |
| **4** | `gcc -Wall -Wextra -pthread -o library_reservation library_reservation.c` | `./library_reservation` |
| **5** | `gcc -Wall -Wextra -pthread server.c events.c net_util.c -o server`<br>

<br>`gcc -Wall -Wextra -pthread client.c net_util.c -o client` | `./server` then `./client` |

---

## 5. Project 1: Investigating and Reverse Engineering an ELF Executable

### 5.1 Overview

`program.c` implements a bank transaction processing simulator using a global account balance (`double balance = 1000.00`), a `struct transaction` definition, dynamic heap allocation via `malloc()`/`free()`, and exactly three user-defined functions (`init_transactions`, `process_transactions`, and `print_summary`) alongside `main()`.

The project investigates the compiled ELF binary across four stages:

* **Part A (Development):** Compiling without optimization (`-O0`) or inlining (`-fno-inline`), then stripping symbol tables (`strip`).
* **Part B (Static Analysis):** Inspecting ELF headers, section layouts (`.text`, `.data`, `.bss`, `.plt`, `.got`), dynamic linking, and reconstructing functions, loops, and branches from x86-64 disassembly (`readelf` and `objdump`).
* **Part C (Dynamic Analysis):** Tracing kernel system calls (`execve`, `brk`, `mmap`, `fstat`, `write`, `exit_group`) via `strace`.
* **Part D (Runtime Debugging):** Inspecting call stacks and comparing global (`.data`), heap (`malloc`), and stack memory addresses in `gdb`.

### 5.2 Compile

Run from the `project1_reverse_engineering/` folder:

```bash
# 1. Build stripped production executable (Parts A, B, and C)
gcc -Wall -O0 -fno-inline -o program program.c
strip program

# 2. Build unstripped debug executable with DWARF symbols (Part D)
gcc -Wall -O0 -g -fno-inline -o program_debug program.c

```

### 5.3 Run & Inspect

Execute the binary and run the static, dynamic, and debugging analysis commands:

```bash
# Run the stripped binary
./program

# Part B: Static ELF and disassembly inspection
readelf -h program
readelf -S program
readelf -d program
objdump -d -M intel program

# Part C: System call tracing
strace ./program

# Part D: Interactive memory and call-stack debugging
gdb ./program_debug

```

Inside `gdb ./program_debug`, set breakpoints and inspect memory regions:

```gdb
break _start
break main
break process_transactions
run
continue
continue
backtrace
next
print balance
print &balance
print *tx@5
print i
print &i

```

### 5.4 Inputs

The program requires no interactive runtime input. It initializes a starting global balance of `$1000.00` and dynamically allocates a 5-element `struct transaction` array populated with:

| Index | Transaction ID | Type | Amount |
| --- | --- | --- | --- |
| `0` | `101` | `"deposit"` | `$500.00` |
| `1` | `102` | `"withdrawal"` | `$200.00` |
| `2` | `103` | `"deposit"` | `$150.50` |
| `3` | `104` | `"withdrawal"` | `$75.25` |
| `4` | `105` | `"deposit"` | `$300.00` |

### 5.5 Expected Output

#### Standard Program Output (`./program`)

```text
Initial Balance:   $1000.00

ID 101: Deposited $500.00
ID 102: Withdrew $200.00
ID 103: Deposited $150.50
ID 104: Withdrew $75.25
ID 105: Deposited $300.00

--- Account Summary ---
Total Deposits:    $950.50
Total Withdrawals: $275.25
Final Balance:     $1675.25

```

#### Expected Analysis Findings (Parts B, C, and D)

* **Static Analysis (`readelf` / `objdump`):**
* **Format & Type:** `ELF64`, `x86-64` little-endian, `DYN` (Position-Independent Executable), dynamically linked against `libc.so.6`.
* **Sections:** `.text` holds executable code; `.data` holds initialized global `balance`; `.bss` holds zero-initialized globals; `.plt`/`.plt.sec` and `.got` handle lazy runtime resolution of `malloc`, `printf`/`puts`, `strcmp`, and `free`.


* **Dynamic Analysis (`strace ./program`):**
* Startup (`execve`, `openat`, `read`, `close`), memory management (`brk` expanding the heap for `malloc`, `mmap` mapping `libc.so.6`), I/O (`fstat(1, ...)` detecting line-buffered `stdout`, `write(1, ...)`), and termination (`exit_group(0)`).


* **GDB Memory Inspection (`./program_debug`):**
* **Global (`&balance`):** Located in the `.data` segment (`0x555555558010` range), persisting for the entire program lifetime.
* **Heap (`tx`):** Allocated via `malloc()` (`0x5555555596b0` range), persisting across function calls until `free(tx_list)`.
* **Stack (`&i`):** Located in high memory (`0x7fffffffe31c` range), automatically allocated and reclaimed with `process_transactions`'s stack frame.



---

## 6. Project 2: Assembly-Based Sensor Data Validation

### 6.1 Overview

`sensor_stats.asm` reads a text file named `sensor_readings.txt` (one measurement per line), validates each line, and prints statistics. It uses raw Linux system calls (`open`, `read`, `close`, `write`, `exit`) and no C library.

A line is a valid measurement only if it is a whole number from `0` to `100` inclusive. Everything else is invalid:

* Letters or mixed text (`invalid`, `12abc`)
* Negative numbers (`-5`) and explicit signs (`+5`)
* Numbers above `100` (`101`)
* Leading or trailing spaces (` 7`)
* Empty lines

Both Unix (`LF`) and Windows (`CRLF`) line endings are accepted. A last line without a trailing newline is still counted, and leading zeros are accepted (`007` counts as `7`).

### 6.2 Compile

Run from the `project2_assembly/` folder:

```bash
nasm -f elf64 sensor_stats.asm -o sensor_stats.o
ld sensor_stats.o -o sensor_stats

```

### 6.3 Run

```bash
./sensor_stats

```

The program takes no command-line arguments. It always reads `sensor_readings.txt` from the current directory, so run it from the folder that contains that file.

### 6.4 Input

`sensor_readings.txt`, one entry per line. The sample file:

```text
25
30
invalid
18
42
-5

```

**Limit:** The file is read in one `read` syscall of up to 64 KB (`65,536` bytes).

### 6.5 Expected Output

The output is always these six lines:

```text
Total records: X
Valid measurements: Y
Invalid measurements: Z
Sum of valid measurements: S
Minimum measurement: MIN
Maximum measurement: MAX

```

* **Test A — Sample file above (LF endings):**
```text
Total records: 6
Valid measurements: 4
Invalid measurements: 2
Sum of valid measurements: 115
Minimum measurement: 18
Maximum measurement: 42

```


*(Note: The assignment brief contains a typographical error showing a sum of `70` and maximum of `30` for this input; `25 + 30 + 18 + 42 = 115` and the maximum valid value is `42`.)*
* **Test B — Same data with Windows (`CRLF`) line endings:**
Output is identical to Test A.
* **Test C — Boundaries, empty line, and junk (`10`, empty line, `101`, `100`, `0`, `12abc`, ` 7`, `007`):**
```text
Total records: 8
Valid measurements: 4
Invalid measurements: 4
Sum of valid measurements: 117
Minimum measurement: 0
Maximum measurement: 100

```


*(Valid values: `10`, `100`, `0`, `007` (`7`). Invalid values: empty line, `101`, `12abc`, ` 7`.)*
* **Test D — No valid measurements (`abc`, empty line, `-1`):**
```text
Total records: 3
Valid measurements: 0
Invalid measurements: 3
Sum of valid measurements: 0
Minimum measurement: N/A
Maximum measurement: N/A

```


* **Test E — Empty file:**
```text
Total records: 0
Valid measurements: 0
Invalid measurements: 0
Sum of valid measurements: 0
Minimum measurement: N/A
Maximum measurement: N/A

```


* **Test F — File missing or unreadable:**
```text
Error: cannot open sensor_readings.txt

```


Exits with status code `1` (`0` on success; verify with `echo $?`).

### 6.6 Creating the Test Files

```bash
printf '25\n30\ninvalid\n18\n42\n-5\n' > sensor_readings.txt              # Test A
printf '25\r\n30\r\ninvalid\r\n18\r\n42\r\n-5\r\n' > sensor_readings.txt   # Test B
printf 'abc\n\n-1\n' > sensor_readings.txt                                 # Test D
: > sensor_readings.txt                                                    # Test E
rm sensor_readings.txt                                                     # Test F

```

---

## 7. Project 3: Python C Extension for IoT Sensor Data

### 7.1 Overview

`sensor_processor` is a native Python 3 extension module built with the Python C API (`<Python.h>`) and `setuptools`. It moves sensor filtering and statistics out of interpreted Python loops into compiled, `-O2`-optimized C code. All calculations use C `double` values, and inputs are validated before processing.

| Function | Returns | Description |
| --- | --- | --- |
| `filter_readings(data, minimum, maximum)` | `list` of `float` | Keeps readings inside the inclusive `[minimum, maximum]` range |
| `count_outliers(data, minimum, maximum)` | `int` | Counts readings outside the inclusive range |
| `moving_average(data, window)` | `list` of `float` | Average of each contiguous group of `window` readings (sliding sum, $O(n)$) |
| `maximum_difference(data)` | `float` | Largest reading minus smallest reading |
| `sensor_summary(data)` | `dict` | Returns `samples`, `minimum`, `maximum`, `average`, and `above_average` |

### 7.2 Compile

Run from the `project3_c_extension/` folder using either option:

**Option A: `setuptools` (recommended)**

```bash
python3 setup.py build_ext --inplace

```

This compiles `sensor_processor.c` with `-O2 -Wall -Wextra` and creates `sensor_processor.cpython-<version>-x86_64-linux-gnu.so` in the current folder.

**Option B: Plain `gcc**`

```bash
gcc -O2 -Wall -Wextra -shared -fPIC $(python3-config --includes) \
    sensor_processor.c -o sensor_processor$(python3-config --extension-suffix)

```

*(The output filename must retain the `--extension-suffix` ending so Python's importer can locate the module.)*

### 7.3 Run

Quick verification (expected output: `30.0`):

```bash
python3 -c "import sensor_processor; print(sensor_processor.maximum_difference([10.0, 25.0, 40.0, 15.0]))"

```

Full test suite and benchmark:

```bash
python3 test_sensor_processor.py

```

*(Run Python from the directory containing the compiled `.so` file so `import sensor_processor` succeeds.)*

### 7.4 Inputs

| Argument | Accepted Values |
| --- | --- |
| `data` | A `list` or `tuple` of `int` or `float` values (any other container or item type is rejected) |
| `minimum`, `maximum` | Finite numbers (`int` or `float`) with `minimum <= maximum` |
| `window` | An integer from `1` to `len(data)` inclusive |

`NaN` and `inf` (`-inf`) values in `data` are rejected.

### 7.5 Expected Output

#### Normal Usage

```python
filter_readings([10.5, 25.0, 110.0, 35.5], 20.0, 40.0)  # -> [25.0, 35.5]
count_outliers([10.5, 25.0, 110.0, 35.5], 20.0, 40.0)   # -> 2
moving_average([10.0, 20.0, 30.0, 40.0], 2)             # -> [15.0, 25.0, 35.0]
maximum_difference([10.0, 25.0, 40.0, 15.0])            # -> 30.0
sensor_summary([10.0, 20.0, 30.0, 40.0])
# -> {'samples': 4, 'minimum': 10.0, 'maximum': 40.0, 'average': 25.0, 'above_average': 2}

```

Tuples behave identically to lists, integers are promoted to `float`, and range boundaries are inclusive (`[20.0, 40.0, 40.1]` with range `20` to `40` returns `[20.0, 40.0]`).

#### Empty Input Handling

| Call | Result / Exception |
| --- | --- |
| `filter_readings([], 0.0, 1.0)` | `[]` |
| `count_outliers([], 0.0, 1.0)` | `0` |
| `moving_average([], 2)` | `ValueError: window must be between 1 and len(data)` |
| `maximum_difference([])` | `ValueError: data must not be empty` |
| `sensor_summary([])` | `ValueError: data must not be empty` |

#### Invalid Input Exceptions

| Condition | Raised Exception |
| --- | --- |
| `data` is a `str` or `dict` | `TypeError: data must be a list or a tuple` |
| An element in `data` is a `str` | `TypeError: must be real number, not str` |
| `minimum > maximum` | `ValueError: minimum must not be greater than maximum` |
| `window <= 0` or `window > len(data)` | `ValueError: window must be between 1 and len(data)` |
| `window` is a `float` (`2.5`) | `TypeError: 'float' object cannot be interpreted as an integer` |
| `NaN` in `data` | `ValueError: readings must be finite numbers` |
| Wrong argument count | `TypeError: function takes exactly 3 arguments (1 given)` |

#### Benchmark Output (1,000,000 Readings)

```text
C extension sensor_summary : 0.0117 s
Pure Python equivalent     : 0.0396 s

```

*(Exact timings vary by hardware; the C implementation runs roughly 3–4x faster than pure Python.)*

### 7.6 Time and Space Complexity

| Function | Time Complexity | Extra Space |
| --- | --- | --- |
| `filter_readings` | $O(n)$ | $O(k)$ for the $k$ retained readings |
| `count_outliers` | $O(n)$ | $O(1)$ |
| `moving_average` | $O(n)$ (sliding window sum) | $O(n - \text{window} + 1)$ |
| `maximum_difference` | $O(n)$ | $O(1)$ |
| `sensor_summary` | $O(n)$ (two passes) | $O(1)$ |

---

## 8. Project 4: Multithreaded Library Book Reservation System

### 8.1 Overview

A concurrent producer-consumer simulation in C using POSIX threads (`pthread`), a fixed-capacity circular buffer (`QUEUE_CAPACITY = 5`), a mutex (`pthread_mutex_t`), and condition variables (`pthread_cond_t`).

Three threads cooperate:

| Thread | Role | Behavior |
| --- | --- | --- |
| **Student** | Producer | Generates `15` sequential reservation requests (`1` per second) and enqueues them. Blocks on `not_full` when the queue reaches capacity (`5`). |
| **Library Staff** | Consumer | Dequeues pending requests and blocks on `not_empty` when the queue is empty. Simulates a `3`-second verification, then approves or rejects each request based on book availability. |
| **Monitor** | Reporter | Wakes every `4` seconds via `pthread_cond_timedwait` (and immediately upon completion) to report overall metrics and a per-book breakdown of approved and rejected reservations. |

### 8.2 Compile

Run from the `project4_library_reservation/` folder:

```bash
gcc -Wall -Wextra -pthread -o library_reservation library_reservation.c

```

### 8.3 Run

```bash
./library_reservation

```

The simulation processes `15` requests with a `3`-second verification delay each, so a complete run takes approximately `45` seconds.

### 8.4 Inputs

The simulation is self-contained and requires no interactive runtime input. All parameters are preconfigured via constants and a read-only catalog:

* **Total Requests:** `15` (`reservation_id` `1` through `15`)
* **Queue Capacity:** `5` pending requests
* **Availability Rule:** Books with **even IDs** are available (approved); books with **odd IDs** are unavailable (rejected).

| Book ID | Title | Availability |
| --- | --- | --- |
| `101` | The C Programming Language | Odd $\rightarrow$ Unavailable |
| `102` | Operating System Concepts | Even $\rightarrow$ Available |
| `103` | Computer Networks | Odd $\rightarrow$ Unavailable |
| `104` | Clean Code | Even $\rightarrow$ Available |
| `105` | Introduction to Algorithms | Odd $\rightarrow$ Unavailable |
| `106` | Design Patterns | Even $\rightarrow$ Available |

### 8.5 Expected Output

The terminal displays real-time logs of submissions, queue-full blocking, approvals/rejections, periodic monitor reports, and clean thread termination (`...` indicates omitted intermediate lines):

```text
=== University Library Book Reservation System ===
Queue Capacity: 5 | Total Requests: 15

[Staff]   Queue EMPTY (0/5). Waiting for reservation requests...
[Student] Submitted Reservation #1 | Book ID: 101 ("The C Programming Language") | Queue: 1/5
[Staff]   Processing Reservation #1 (Book ID: 101) | Queue: 0/5
[Student] Submitted Reservation #2 | Book ID: 102 ("Operating System Concepts") | Queue: 1/5
[Student] Submitted Reservation #3 | Book ID: 103 ("Computer Networks") | Queue: 2/5
[Staff]   REJECTED Reservation #1 | Book ID: 101 ("The C Programming Language") is unavailable.
[Staff]   Processing Reservation #2 (Book ID: 102) | Queue: 1/5
[Student] Submitted Reservation #4 | Book ID: 104 ("Clean Code") | Queue: 2/5

==================== MONITOR REPORT ====================
  Total Submitted:      4 / 15
  Total Processed:      1 / 15
  Approved:             0
  Rejected:             1
  Current Queue Size:   2 / 5
--------------------------------------------------------
  Book Title                     | Approved | Rejected
--------------------------------------------------------
  The C Programming Language     | 0        | 1
  Operating System Concepts      | 0        | 0
  Computer Networks              | 0        | 0
  Clean Code                     | 0        | 0
  Introduction to Algorithms     | 0        | 0
  Design Patterns                | 0        | 0
========================================================

...
[Student] Queue FULL (5/5). Waiting to submit Reservation #9...
...
[Student] All 15 reservation requests submitted. Producer exiting.
...
[Staff]   All 15 reservations processed. Consumer exiting.

==================== MONITOR REPORT ====================
  Total Submitted:      15 / 15
  Total Processed:      15 / 15
  Approved:             7
  Rejected:             8
  Current Queue Size:   0 / 5
--------------------------------------------------------
  Book Title                     | Approved | Rejected
--------------------------------------------------------
  The C Programming Language     | 0        | 3
  Operating System Concepts      | 3        | 0
  Computer Networks              | 0        | 3
  Clean Code                     | 2        | 0
  Introduction to Algorithms     | 0        | 2
  Design Patterns                | 2        | 0
========================================================

[Monitor] Monitoring complete. Monitor exiting.

All threads joined and resources cleaned up. Goodbye.

```

**Verification Checklist:**

* Queue size stays within `[0, 5]` at all times.
* Producer logs `Queue FULL` and pauses when `5` requests are pending.
* Consumer logs `Queue EMPTY` and waits when `0` requests are pending.
* Final report confirms `Submitted = 15`, `Processed = 15`, `Approved = 7`, and `Rejected = 8`.
* All three threads exit and are joined before synchronization primitives are destroyed.

---

## 9. Project 5: Concurrent TCP University Event Registration

### 9.1 Overview

A multi-client TCP client-server system written in C. Students connect to a central server over TCP, authenticate with a student ID, view events, and register for available seats. Each client session runs in its own detached POSIX thread while shared event records are protected by mutexes so no event can ever be over-booked under simultaneous load.

| Event ID | Name | Capacity |
| --- | --- | --- |
| `101` | AI Workshop | `5` |
| `102` | Cybersecurity Seminar | `4` |
| `103` | Research Conference | `6` |

* **Authorized Student IDs:** `S1001` through `S1012` (`12` valid students).
* **Features:** Line-based text protocol, authentication enforcement, duplicate/capacity validation, timestamped server logging, 120-second idle timeout, graceful shutdown on `Ctrl+C`, disk persistence (`registrations.txt`), and asynchronous `NOTICE` broadcasts when an event fills up.

### 9.2 Compile

Run from the `project5_tcp_registration/` folder:

```bash
gcc -Wall -Wextra -pthread server.c events.c net_util.c -o server
gcc -Wall -Wextra -pthread client.c net_util.c -o client

```

### 9.3 Run

**Server (Terminal 1):**

```bash
./server            # listens on default port 8080
./server 9000       # optional: listen on a custom port

```

Stop the server with `Ctrl+C` (`SIGINT`). It notifies connected clients, waits for active sessions to close, and prints final registration counts.

**Clients (Terminals 2, 3, ...; up to 10 concurrent clients):**

```bash
./client                         # connects to 127.0.0.1 port 8080
./client 192.168.1.20 8080       # optional: custom IPv4 address and port

```

*(The server argument must be an IPv4 address rather than a hostname.)*

### 9.4 Inputs

1. **Student ID:** Enter an authorized ID (e.g., `S1001`).
2. **Menu Selection (`Event ID to register (L = list, 0 = exit):`):**
* `101`, `102`, or `103` — Registers the authenticated student for that event.
* `L` — Refreshes and displays the current event table.
* `0` — Disconnects gracefully and closes the client session.



The client also supports piped input for automated testing:

```bash
printf 'S1001\n101\n0\n' | ./client

```

### 9.5 Expected Output

#### Interactive Client Session

```text
[SUCCESS] Connected to University Event Registration Server
Enter student ID: S1001
[SUCCESS] Authenticated as S1001

ID     Event                    Capacity  Registered  Available
101    AI Workshop              5         0           5
102    Cybersecurity Seminar    4         0           4
103    Research Conference      6         0           6

Event ID to register (L = list, 0 = exit): 101
[SUCCESS] Registered for event 101. Places left: 4
Event ID to register (L = list, 0 = exit): 0
[SUCCESS] Goodbye S1001
Registration session closed. Goodbye, S1001.

```

#### Authentication Failure

```text
Enter student ID: X9999
[ERROR] Authentication failed: unknown student ID
Authentication failed. Closing connection.

```

#### Edge-Case Responses

| Scenario | Message Displayed |
| --- | --- |
| Duplicate registration by same student | `[ERROR] Already registered for event 101` |
| Event has reached capacity | `[ERROR] Event 102 is full` |
| Non-existent event ID | `[ERROR] Event 999 does not exist` |
| Non-numeric event input | `[ERROR] Invalid event ID` |
| Another client claims the final seat | `[NOTICE] Event 102 is now full` |
| Server stops during active session | `[ERROR] Server shutting down` followed by `[ERROR] Connection to server lost.` |
| Client idle for 120 seconds | `[ERROR] Idle timeout, goodbye` |
| More than 10 simultaneous clients | `[ERROR] Server is full, try again later` |
| Command sent before `LOGIN` | `ERR Please login first.` |

#### Server Log Output (Terminal 1)

```text
 Multi-Threaded TCP Server listening on port 8080 (Ctrl+C to stop)
 New connection from 127.0.0.1:41234 (slot 0)
 Student S1001 authenticated (127.0.0.1:41234)
 Connected clients (1): S1001
 S1001 REGISTERED for event 101 (places left: 4)
 S1001 ended the session (QUIT)
 Connected clients: 0

```

*(Abruptly terminated clients are logged as `<ID> disconnected (connection closed by client)` without affecting other sessions.)*

### 9.6 Automated Demo

Compile both `server` and `client` first, ensure port `8080` is free, and run:

```bash
chmod +x run_demo.sh
./run_demo.sh > demo_output.txt 2>&1

```

The script runs for ~40 seconds and verifies 10 scenarios:

| Test | Scenario | Expected Result |
| --- | --- | --- |
| **1** | Login, list events, register | Registration succeeds; 4 places left in event `101` |
| **2** | Unknown student ID | Authentication rejected |
| **3** | Duplicate registration | Rejected (`Already registered for event 101`) |
| **4** | Unknown event ID & invalid text | Error returned; session remains active |
| **5** | 8 clients race for event `102` (capacity 4) | Exactly 4 succeed; 4 rejected |
| **6** | Registration on full event | Rejected (`Event 102 is full`) |
| **7** | 12 clients race for event `103` (capacity 6) | Exactly 6 succeed; 6 rejected |
| **NOTICE** | Event `102` reaches capacity | 7 waiting clients receive broadcast `NOTICE` |
| **8** | Client killed via `kill -9` | Server logs disconnect cleanly and stays alive |
| **9** | Raw connection sends `LIST` before `LOGIN` | Rejected with `ERR Please login first.` |
| **10** | Server receives `SIGINT` with active client | Client receives shutdown notice and disconnects cleanly |

Final summary at the end of `demo_output.txt`:

```text
Event 101: 1  Event 102: 4  Event 103: 6

[..] Final registration counts:
  Event 101 (AI Workshop): 1/5 registered
  Event 102 (Cybersecurity Seminar): 4/4 registered
  Event 103 (Research Conference): 6/6 registered

```

### 9.7 Persistence & Protocol Summary

* **Storage & Reset:** Successful registrations are appended to `registrations.txt` (`<event_id> <student_id>`) and reloaded on server startup. To reset state, stop the server and run `rm -f registrations.txt` (`run_demo.sh` resets this file automatically).
* **Line-Based Protocol (`\n`-terminated):**
* `LOGIN <student_id>` $\rightarrow$ `OK ...` or `ERR ...`
* `LIST` $\rightarrow$ `EVENTS`, `EVENT <id>|<name>|<capacity>|<registered>`, `END`
* `REGISTER <event_id>` $\rightarrow$ `OK ...` or `ERR ...`
* `QUIT` $\rightarrow$ `OK Goodbye <student_id>`
* Server push: `NOTICE <message>`


* **Concurrency Design:** One detached worker thread per client (`main` only calls `accept()`), protected by three separate mutexes (event state, connected-client table, and log output). Capacity checks and counter increments occur atomically under the event mutex without performing network I/O inside the critical section.

---

## 10. Troubleshooting

| Problem | Fix |
| --- | --- |
| `nasm: command not found` | Install NASM: `sudo apt install nasm` |
| `Python.h: No such file or directory` | Install Python development headers: `sudo apt install python3-dev` |
| `ModuleNotFoundError: No module named 'sensor_processor'` | Build the `.so` extension first and run Python from `project3_c_extension/` |
| `Error: cannot open sensor_readings.txt` | Run `./sensor_stats` from inside `project2_assembly/` where `sensor_readings.txt` resides |
| `undefined reference to pthread_create` | Add `-pthread` to the `gcc` compilation command |
| `Bind failed: Address already in use` | Stop any running `./server` instance, or start on another port: `./server 9000` and `./client 127.0.0.1 9000` |
| `Connection Failed` in `./client` | Ensure `./server` is running first and the IPv4 address and port match |
| `run_demo.sh` shows unexpected counts | Delete `registrations.txt`, ensure no background `./server` is running, and re-run `./run_demo.sh` |

```

<FollowUp label="Would you like me to draft the written Analysis Report (Parts B, C, and D) for Project 1 to save in project1_reverse_engineering/analysis_report.md?" query="Write a complete, ready-to-save analysis_report.md for Project 1 covering Parts B, C, and D using my bank_system disassembly, strace, and GDB findings."/>

```
