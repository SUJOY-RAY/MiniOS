# MiniOS Project Documentation

> **MiniOS** — A hosted application launcher (Milestone 1) and x86_64 kernel (Milestone 2)
> for detecting and launching Java (.java/.jar) and Node.js (.js) applications.
>
> **Status:** Milestone 1 complete; Milestone 2 Step 1 (kernel foundation) complete.
> **Platform:** Windows (hosted), x86_64 (native kernel target)
> **Last updated:** December 10, 2026

---

## 1. Project Overview

MiniOS is an operating system project built in two milestones:

| Milestone | Goal | Status |
|-----------|------|--------|
| **Milestone 1** | Hosted C application launcher for Windows that detects Java/Node.js runtimes and launches .java, .jar, .js apps | ✅ Complete |
| **Milestone 2** | Native x86_64 MiniOS kernel (memory, interrupts, processes, syscalls, filesystem) | 🚧 Step 1 complete |

### Design Principles

1. **Component separation** — Each subsystem has a single responsibility and lives in its own `.c`/`.h` pair. No component knows about internals of another beyond its public API.
2. **Hosted first, native later** — The launcher runs on Windows using MinGW-w64 GCC. The native kernel will use a separate `x86_64-elf` cross-compiler later.
3. **No custom JVM/JS engine** — Integrate OpenJDK and Node.js/V8/libuv rather than writing new runtimes.
4. **OS-neutral types** — `system/abi/minios_types.h` is the shared contract between hosted code and the future native kernel.

---

## 2. Directory Structure

```
MiniOS/
├── DOCUMENTATION.md          # This file
├── Makefile                  # Hosted launcher build (Milestone 1)
├── .gitignore                # Ignores *.o, *.exe, *.class
├── runtime-tests/            # Verified test applications
│   ├── launcher.c            # Test driver / main entry point
│   ├── java/
│   │   ├── Hello.java        # Verified Java test app
│   │   └── Hello.class       # Compiled Java bytecode
│   └── node/
│       └── hello.js          # Verified Node.js test app
├── system/                   # Shared system components
│   └── abi/
│       └── minios_types.h    # OS-neutral types / status codes / formats
├── system/runtime/           # Runtime management (hosted launcher)
│   ├── manager/
│   │   ├── format_detector.h/.c   # Extension → format mapping
│   │   ├── runtime_manager.h/.c   # Runtime detection via PATH
│   │   └── application_launcher.h/.c # Spawn, wait, exit capture
│   ├── java/                 # (reserved for java_manager — future)
│   └── node/                 # (reserved for node_manager — future)
└── kernel/                   # Native x86_64 kernel (Milestone 2)
    ├── Makefile              # Kernel build system
    ├── make_disk.ps1         # Disk image creation script
    ├── kernel.c              # Minimal C kernel (future integration)
    ├── linker.ld             # Linker script
    ├── boot/
    │   ├── boot.asm          # Stage-1 boot sector (512 bytes)
    │   ├── entry.asm         # Kernel entry: real→protected→long mode
    │   ├── test_pm.asm       # (test artifact — protected mode test)
    │   └── test_lm.asm       # (test artifact — long mode test)
    ├── memory/               # (reserved — page allocator, paging, heap)
    ├── interrupts/           # (reserved — IDT, PIC, exceptions)
    ├── process/              # (reserved — PCB, scheduler, context switch)
    ├── syscall/              # (reserved — syscall handler, dispatch)
    ├── drivers/              # (reserved — keyboard, timer, VGA)
    └── fs/                   # (reserved — VFS, initramfs)
```

---

## 3. Hosted Launcher (Milestone 1)

### 3.1 `system/abi/minios_types.h`

**Purpose:** Shared, OS-neutral type definitions used by both the hosted launcher and the future native kernel. This header is the contract between runtimes and the kernel ABI.

**Contents:**

#### `minios_status_t` enum
| Constant | Value | Meaning |
|----------|-------|---------|
| `MINIOS_OK` | 0 | Success |
| `MINIOS_ERR_NOT_FOUND` | -1 | Runtime or file not found |
| `MINIOS_ERR_UNSUPPORTED` | -2 | File format not supported |
| `MINIOS_ERR_LAUNCH_FAILED` | -3 | Process spawn/execution failed |
| `MINIOS_ERR_INVALID_ARG` | -4 | Invalid argument passed |

#### `app_format_t` enum
| Constant | Value | Meaning |
|----------|-------|---------|
| `APP_FORMAT_UNKNOWN` | 0 | Unrecognised file type |
| `APP_FORMAT_JAVA_SOURCE` | 1 | `.java` — Java source file (javac/java source-file mode) |
| `APP_FORMAT_JAVA_JAR` | 2 | `.jar` — Java archive (`java -jar`) |
| `APP_FORMAT_NODE_SOURCE` | 3 | `.js` — Node.js source file |
| `APP_FORMAT_NODE_PACKAGE` | 4 | `package.json` — Node.js package (`npm start`) |

#### `runtime_t` struct
| Field | Type | Purpose |
|-------|------|---------|
| `name` | `const char *` | Runtime identifier ("java", "node") |
| `display_name` | `const char *` | Human-readable name ("OpenJDK / Java", "Node.js") |
| `executable` | `const char *` | Binary name resolved via PATH |
| `install_path` | `const char *` | Resolved install root (optional, currently NULL) |
| `available` | `int` | 1 if executable was located on PATH, 0 otherwise |

#### `MAX_RUNTIMES`
- Value: `8`
- Maximum number of runtimes that can be registered in the static table.

---

### 3.2 `system/runtime/manager/format_detector.h`

**Purpose:** Declares the public API for detecting application formats from filenames. This component identifies formats only; it does **not** launch anything.

**Functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `detect_format` | `app_format_t detect_format(const char *filename)` | Inspects the filename extension (case-insensitive) and returns the matching `app_format_t`. Returns `APP_FORMAT_UNKNOWN` for unrecognised types. Special-cases `package.json`. |
| `format_name` | `const char *format_name(app_format_t fmt)` | Returns a human-readable string for a format (e.g. "Java source (.java)", "unknown"). |
| `is_java_format` | `int is_java_format(app_format_t fmt)` | Returns 1 if the format is Java source or Java JAR. |
| `is_node_format` | `int is_node_format(app_format_t fmt)` | Returns 1 if the format is Node.js source or Node.js package. |

---

### 3.3 `system/runtime/manager/format_detector.c`

**Purpose:** Implements extension-to-application-format mapping.

**Static helper functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `get_extension` | `static const char *get_extension(const char *filename)` | Returns pointer to the file extension including the dot (e.g. ".java"), or NULL if no dot. Uses `strrchr` to find the last dot. |
| `str_equal_ci` | `static int str_equal_ci(const char *a, const char *b)` | Case-insensitive string comparison using `tolower`. Returns 1 if equal, 0 otherwise. |

**Public functions:**

| Function | Logic |
|----------|-------|
| `detect_format` | 1. Returns `APP_FORMAT_UNKNOWN` for NULL/empty filename.<br>2. Special-cases `package.json` → `APP_FORMAT_NODE_PACKAGE`.<br>3. Gets extension via `get_extension`.<br>4. Matches `.java` → JAVA_SOURCE, `.jar` → JAVA_JAR, `.js` → NODE_SOURCE.<br>5. Falls through to `APP_FORMAT_UNKNOWN`. |
| `format_name` | Switch statement returning descriptive strings for each format; "unknown" for default. |
| `is_java_format` | Returns `fmt == JAVA_SOURCE \|\| fmt == JAVA_JAR`. |
| `is_node_format` | Returns `fmt == NODE_SOURCE \|\| fmt == NODE_PACKAGE`. |

**Format mapping table:**

| Extension | Format | Launch command |
|-----------|--------|---------------|
| `.java` | `APP_FORMAT_JAVA_SOURCE` | `java <file.java>` (source-file mode) |
| `.jar` | `APP_FORMAT_JAVA_JAR` | `java -jar <file.jar>` |
| `.js` | `APP_FORMAT_NODE_SOURCE` | `node <file.js>` |
| `package.json` | `APP_FORMAT_NODE_PACKAGE` | `npm start` |
| other | `APP_FORMAT_UNKNOWN` | Error |

---

### 3.4 `system/runtime/manager/runtime_manager.h`

**Purpose:** Declares the public API for detecting installed runtimes and tracking their availability. This component manages runtimes only; it does **not** detect formats or launch applications.

**Functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `runtime_init` | `int runtime_init(runtime_t *runtimes, int max_count)` | Populates the static registry and (optionally) the caller's array with default runtimes (java, node). Detects availability by searching PATH. Returns count registered (<= max_count). |
| `runtime_find` | `runtime_t *runtime_find(const char *name)` | Looks up a runtime by name in the static registry. Returns pointer or NULL. |
| `runtime_is_available` | `int runtime_is_available(const char *name)` | Returns 1 if the named runtime is installed and usable, 0 otherwise. |
| `runtime_executable` | `const char *runtime_executable(const char *name)` | Returns the executable name (e.g. "java") or NULL. |
| `runtime_detect_all` | `int runtime_detect_all(void)` | Re-scans PATH and refreshes availability for all known runtimes. |

---

### 3.5 `system/runtime/manager/runtime_manager.c`

**Purpose:** Detects installed runtimes on the host (Windows) and tracks availability. Native MiniOS will later replace PATH-based detection with a MiniOS-native runtime registry.

**Static data:**

| Variable | Type | Purpose |
|----------|------|---------|
| `g_runtimes` | `static runtime_t[MAX_RUNTIMES]` | Static registry of all known runtimes. |
| `g_runtime_count` | `static int` | Number of runtimes currently registered. |

**Default runtime catalogue (`k_default_runtimes`):**

| name | display_name | executable |
|------|-------------|------------|
| "java" | "OpenJDK / Java" | "java" |
| "node" | "Node.js" | "node" |

**Static helper functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `file_exists` | `static int file_exists(const char *path)` | Checks if a file exists and is accessible. Uses `_access` on Windows, `access` on POSIX. |
| `find_in_path` | `static char *find_in_path(const char *name)` | Searches PATH directories for an executable. On Windows also tries `.exe`, `.cmd`, `.bat` suffixes. Returns malloc'd path (caller frees) or NULL. |

**`find_in_path` algorithm:**
1. If `name` contains `/` or `\`, check it directly as a path.
2. Otherwise, read the `PATH` environment variable.
3. Tokenise PATH by `;` (Windows) / `:` (POSIX).
4. For each directory, try each suffix (`.exe`, `.cmd`, `.bat`, or empty).
5. If `file_exists(candidate)`, return the malloc'd candidate path.
6. Free the PATH copy and return NULL if nothing found.

**Public functions:**

| Function | Implementation details |
|----------|----------------------|
| `runtime_init` | Validates `max_count > 0`. Iterates over default runtimes (up to `max_count`). For each: copies fields from `k_default_runtimes`, calls `find_in_path` to set `available`, frees the found path, and mirrors the entry into the caller's array if provided. Sets `g_runtime_count = n` and returns `n`. |
| `runtime_find` | Linear search of `g_runtimes[0..g_runtime_count)` comparing `name` with `strcmp`. Returns `&g_runtimes[i]` or NULL. |
| `runtime_is_available` | Calls `runtime_find`, returns `rt->available` or 0. |
| `runtime_executable` | Calls `runtime_find`, returns `rt->executable` or NULL. |
| `runtime_detect_all` | Calls `runtime_init(g_runtimes, MAX_RUNTIMES)` to re-scan PATH. |

---

### 3.6 `system/runtime/manager/application_launcher.h`

**Purpose:** Declares the public API for launching applications using the appropriate runtime. This component launches applications only; it delegates format detection to `format_detector` and runtime resolution to `runtime_manager`.

**Functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `launch_application` | `int launch_application(const char *filename, char *args[], int arg_count)` | Top-level entry: detects format, resolves runtime, spawns process, waits, reports exit code. Returns child exit code (>=0) or negative `minios_status_t` error. |
| `launch_java` | `int launch_java(const char *filename, char *args[], int arg_count, const runtime_t *rt)` | Launches Java: uses `java -jar` for `.jar`, `java <file.java>` (source-file mode) for `.java`. |
| `launch_node` | `int launch_node(const char *filename, char *args[], int arg_count, const runtime_t *rt)` | Launches Node.js: `node <file.js> [args...]`. |

---

### 3.7 `system/runtime/manager/application_launcher.c`

**Purpose:** Identifies file format, resolves runtime, builds argument vector, spawns process via `_spawnvp` (Windows) / `posix_spawnp` (POSIX), waits, and reports exit status.

**Static helper functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `build_argv` | `static char **build_argv(...)` | Allocates and builds a NULL-terminated `argv` array: `[executable, runtime_args..., filename, app_args..., NULL]`. Returns malloc'd array or NULL on allocation failure. |
| `spawn_and_wait` | `static int spawn_and_wait(const char *executable, char **argv)` | Spawns the child process and waits for it to exit. On Windows uses `_spawnvp(_P_WAIT, ...)`. On POSIX uses `posix_spawnp` + `waitpid`. Returns exit status or negative error. |

**`build_argv` layout:**

| Index | Content |
|-------|---------|
| `argv[0]` | `executable` (e.g. "java", "node") |
| `argv[1..runtime_argc]` | `runtime_args` (e.g. `-jar` for `.jar`, empty for `.java`) |
| `argv[runtime_argc+1]` | `filename` (the application file) |
| `argv[runtime_argc+2 .. end-1]` | `args[]` (application arguments passed through) |
| `argv[last]` | `NULL` |

**Public functions:**

| Function | Implementation details |
|----------|----------------------|
| `launch_application` | 1. Validates `filename` non-empty → `MINIOS_ERR_INVALID_ARG`.<br>2. Calls `detect_format(filename)` → `APP_FORMAT_UNKNOWN` returns `MINIOS_ERR_UNSUPPORTED`.<br>3. Determines runtime name: "java" for Java formats, "node" for Node formats.<br>4. Calls `runtime_find(runtime_name)` → NULL returns `MINIOS_ERR_NOT_FOUND`.<br>5. Checks `rt->available` → 0 returns `MINIOS_ERR_NOT_FOUND`.<br>6. Dispatches to `launch_java` or `launch_node`. |
| `launch_java` | 1. Re-detects format (to decide `-jar` flag).<br>2. Sets `runtime_args = {"-jar"}` for `.jar`, empty for `.java` source-file mode.<br>3. Calls `build_argv(rt->executable, runtime_args, runtime_argc, filename, args, arg_count, ...)`.<br>4. Calls `spawn_and_wait`, frees `argv`, returns result. |
| `launch_node` | 1. Sets `runtime_args = {NULL}`, `runtime_argc = 0`.<br>2. Calls `build_argv(rt->executable, NULL, 0, filename, args, arg_count, ...)`.<br>3. Calls `spawn_and_wait`, frees `argv`, returns result. |

**Platform-specific spawn:**

| Platform | API | Notes |
|----------|-----|-------|
| Windows (`_WIN32`) | `_spawnvp(_P_WAIT, executable, argv)` | `_P_WAIT` = wait for child to exit. Return value is child exit code or -1 on failure. `argv` cast to `const char *const *`. |
| POSIX | `posix_spawnp(&pid, executable, NULL, NULL, argv, environ)` + `waitpid` | Uses `WIFEXITED`/`WEXITSTATUS` or `WIFSIGNALED`/`-WTERMSIG` to extract status. |

---

### 3.8 `runtime-tests/launcher.c`

**Purpose:** Test driver / main entry point for the hosted launcher. Exercises the full pipeline: format detection, runtime detection, application launch, exit code reporting.

**`main` flow:**

1. Validates `argc >= 2` → prints usage, returns `MINIOS_ERR_INVALID_ARG`.
2. Sets `filename = argv[1]`, `app_args = &argv[2]`, `app_arg_count = argc - 2`.
3. Calls `detect_format(filename)` and prints format name.
4. Calls `runtime_init(runtimes, MAX_RUNTIMES)` and prints a table of detected runtimes with availability status.
5. Calls `launch_application(filename, app_args, app_arg_count)`.
6. If `rc < 0`: prints error to stderr, returns 1.
7. If `rc >= 0`: prints "application exited with code %d", returns 0.

---

### 3.9 `runtime-tests/java/Hello.java`

**Purpose:** Verified Java test application.

```java
public class Hello {
    public static void main(String[] args) {
        System.out.println("Hello from Java!");
        System.out.println("Running on MiniOS development environment.");
    }
}
```

Compiled to `Hello.class` with `javac`. Launchable via `java Hello.java` (source-file mode) or `java -cp . Hello` (class mode).

---

### 3.10 `runtime-tests/node/hello.js`

**Purpose:** Verified Node.js test application.

```javascript
console.log("Hello from Node.js!");
console.log("Running on MiniOS development environment.");
```

Launchable via `node hello.js`.

---

### 3.11 Root `Makefile` (Hosted Launcher)

**Purpose:** Builds the hosted runtime launcher on Windows using MinGW-w64 GCC.

**Variables:**

| Variable | Default | Purpose |
|----------|---------|---------|
| `CC` | `gcc` | C compiler |
| `CFLAGS` | `-Wall -Wextra -std=c11 -O2 -g` | Compiler flags (warnings, C11, optimisation, debug) |
| `LDFLAGS` | (empty) | Linker flags |
| `INCLUDES` | `-Isystem/abi -Isystem/runtime/manager` | Include paths |
| `SRCS` | 4 `.c` files | Source files |
| `OBJS` | derived from SRCS | Object files |
| `TARGET` | `launcher.exe` | Output binary |

**Targets:**

| Target | Prerequisites | Action |
|--------|---------------|--------|
| `all` | `$(TARGET)` | Build everything |
| `$(TARGET)` | `$(OBJS)` | Link objects into `launcher.exe` |
| `%.o: %.c` | — | Compile each `.c` to `.o` |
| `run-java` | `$(TARGET)` | Run `launcher.exe runtime-tests/java/Hello.java` |
| `run-node` | `$(TARGET)` | Run `launcher.exe runtime-tests/node/hello.js` |
| `clean` | — | Delete `*.o` and `launcher.exe` |

**Note:** The `clean` target uses `del /Q` which works under Windows cmd/MSYS2 make but may need manual cleanup under some shells.

---

## 4. Native Kernel (Milestone 2, Step 1)

### 4.1 Kernel Overview

The native MiniOS kernel is a bare-metal x86_64 kernel that boots on QEMU. Step 1 establishes the foundation: boot sector → protected mode → long mode → minimal kernel that outputs to serial port.

**Boot flow:**

```
BIOS/QEMU loads boot sector at 0x7C00
        ↓
boot.asm: reads kernel sectors (2+) from floppy into 0x7E00
        ↓
jumps to 0x7E00:0x0000 (entry.asm, real mode)
        ↓
entry.asm: CLI, set segments, output 'M' to COM1
        ↓
entry.asm: load GDT, enter protected mode (CR0.PE=1)
        ↓
protected_mode: output 'P', set segments, stack at 0x90000
        ↓
protected_mode: enable PAE (CR4.PAE=1), load PDPTE (CR3)
        ↓
protected_mode: enable long mode (IA32_EFER.LME=1)
        ↓
protected_mode: enable paging (CR0.PG=1) → long mode active
        ↓
long_mode: far jump to 64-bit code segment (0x10)
        ↓
long_mode: output 'L', set segments, stack at kernel_stack_top
        ↓
long_mode: zero all GPRs, call kernel_main
        ↓
kernel_main: init serial, print banner, halt forever
```

### 4.2 `kernel/boot/boot.asm`

**Purpose:** Stage-1 boot sector (exactly 512 bytes with `0xAA55` signature). Loaded by BIOS/QEMU at `0x7C00`. Reads the kernel from floppy sectors 2+ into memory at `0x7E00`, then jumps to it.

**Constants:**
- `[ORG 0x7C00]` — BIOS load address
- Load address: `ES:BX = 0x07E0:0x0000` (= physical `0x7E00`)
- Sectors to read: up to 64 (32 KB)
- Start sector: 2 (sector 1 is the boot sector itself)
- Drive: 0 (floppy), Head: 0, Cylinder: 0

**Labels:**

| Label | Purpose |
|-------|---------|
| `start` | Entry point. Clears interrupts, sets segments/stack, reads kernel, jumps to `0x07E0:0x0000`. |
| `disk_error` | Error handler: prints "Disk read error" via BIOS int 0x10, halts. |
| `print_str` | BIOS teletype output routine (int 0x10, AH=0x0E). Reads bytes from `DS:SI` until null terminator. |

**Messages:**
- `.msg_err`: `"Disk read error\r\n\0"`

**Build:** `nasm -f bin boot/boot.asm -o boot/boot.bin`

---

### 4.3 `kernel/boot/entry.asm`

**Purpose:** Kernel main code. Loaded at `0x7E00` by the boot sector. Performs real-mode → protected-mode → long-mode transitions, sets up minimal paging, and calls `kernel_main`. Also contains a serial port (COM1) driver for debug output.

**`[ORG 0x7E00]`** — Load address set by boot sector.

**Execution stages:**

| Stage | BITS | Key actions | Debug output |
|-------|------|-------------|--------------|
| Real mode | 16 | CLI, segments=0, stack at 0x7C00 | `'M'` via COM1 |
| Protected mode | 32 | LGDT, CR0.PE=1, far jump | `'P'` via COM1 |
| Long mode | 64 | PAE paging, IA32_EFER.LME, CR0.PG, far jump to 0x10 | `'L'` via COM1 |

**GDT (Global Descriptor Table):**

| Selector | Offset | Type | Flags | Purpose |
|----------|--------|------|-------|---------|
| `0x00` | `gdt_start` | Null | — | Required null descriptor |
| `0x08` | `gdt_code32` | Code | Present, Ring 0, Executable, Readable, G=1, D=1 (32-bit), L=0 | Protected mode code |
| `0x10` | `gdt_code64` | Code | Present, Ring 0, Executable, Readable, G=1, D=0 (64-bit), L=1 | Long mode code |
| `0x18` | `gdt_data` | Data | Present, Ring 0, Writable, G=1 | Data segment |

**Paging tables (minimal, identity-map first 2MB):**

| Table | Alignment | Entry 0 | Meaning |
|-------|-----------|---------|---------|
| `pml4_table` | 4096 | `pdpte_table + 3` | Present, R/W |
| `pdpte_table` | 4096 | `pd_table + 3` | Present, R/W |
| `pd_table` | 4096 | `0x83` | Present, R/W, 2MB huge page (PS=1), base=0 |

**Serial port (COM1, port 0x3F8):**

| Register | Offset | Purpose |
|----------|--------|---------|
| `REG_THR` | 0 | Transmitter Holding Register (write) |
| `REG_IER` | 1 | Interrupt Enable Register |
| `REG_FCR` | 2 | FIFO Control Register (write) |
| `REG_LCR` | 3 | Line Control Register |
| `REG_MCR` | 4 | Modem Control Register |
| `REG_LSR` | 5 | Line Status Register |
| `REG_DLL` | 0 | Divisor Latch Low (DLAB=1) |
| `REG_DLM` | 1 | Divisor Latch High (DLAB=1) |

**Serial subroutines:**

| Subroutine | Purpose |
|------------|---------|
| `serial_init` | Configures COM1 at 115200 baud, 8N1, FIFO enabled, RTS/DTR set. |
| `serial_putc` | Writes one character (AL) to COM1, waits for THRE (bit 5 of LSR). |
| `serial_puts` | Writes null-terminated string (DS:SI) to COM1 via `lodsb` loop. |

**Kernel stack:**

| Symbol | Size | Purpose |
|--------|------|---------|
| `kernel_stack` | 16 KB | Stack storage |
| `kernel_stack_top` | — | Top of stack (initial RSP value) |

**Strings:**

| Label | Content |
|-------|---------|
| `msg_banner` | `"MiniOS Kernel v0.1 (Milestone 2, Step 1)\r\n\0"` |
| `msg_longmode` | `"  Entered long mode successfully. 64-bit kernel running.\r\n\0"` |
| `msg_halt` | `"  Halting...\r\n\0"` |

**`kernel_main` (assembly):**
1. Calls `serial_init`
2. Prints `msg_banner`, `msg_longmode`, `msg_halt`
3. Halts forever (`hlt` loop)

**External reference:**
- `extern kernel_main` — the C `kernel_main` (currently defined in `entry.asm` itself; the C version in `kernel.c` is pending cross-compiler integration).

**Build:** `nasm -f bin boot/entry.asm -o boot/entry.bin`

---

### 4.4 `kernel/kernel.c`

**Purpose:** Minimal C kernel main. Currently not linked (pending `x86_64-elf` cross-compiler). Provides the same functionality as the assembly `kernel_main` using C inline assembly for port I/O.

**Serial port configuration:**
- Port: `COM1_PORT = 0x3F8`
- Registers: `REG_THR`, `REG_IER`, `REG_FCR`, `REG_LCR`, `REG_MCR`, `REG_LSR`, `REG_DLL`, `REG_DLM`

**Functions:**

| Function | Signature | Purpose |
|----------|-----------|---------|
| `serial_init` | `static void serial_init(void)` | Sets DLAB=1, divisor=1 (115200 baud), 8N1, FIFO enabled, RTS/DTR. |
| `serial_putc` | `static void serial_putc(char c)` | Polls LSR bit 5 (THRE), writes char to THR. |
| `serial_puts` | `static void serial_puts(const char *s)` | Writes null-terminated string via `serial_putc`. |
| `outb` | `static inline void outb(uint16_t port, uint8_t value)` | Inline assembly `outb` instruction. |
| `inb` | `static inline uint8_t inb(uint16_t port)` | Inline assembly `inb` instruction. |
| `kernel_main` | `void kernel_main(void)` | Initialises serial, prints banner, halts forever with `hlt`. |

**Inline assembly constraints:**
- `outb`: `"a"(value)` → AL, `"d"(port)` → DX
- `inb`: `"=a"(value)` → AL output, `"d"(port)` → DX input
- `hlt`: `::: "memory"` — memory barrier to prevent reordering

---

### 4.5 `kernel/linker.ld`

**Purpose:** Linker script for the kernel. Defines memory layout and section placement.

**Note:** Currently configured for ELF output (MSYS2 `ld` is PE-only and cannot produce raw binaries directly). The `OUTPUT_FORMAT(binary)` directive was removed; `objcopy -O binary` is used instead.

**Sections:**

| Section | Address | Contents |
|---------|---------|----------|
| (start) | `0x7C00` | Boot load address |
| `.text.boot` | after 0x7C00 | Boot code + C `.text` + `.rodata` |
| `.data.boot` | after `.text` | Boot data + C `.data` |
| `.bss.boot` | after `.data` | BSS + stack, aligned to 4096 |
| `/DISCARD/` | — | `.comment`, `.eh_frame`, `.note.*` (discarded) |

**Entry point:** `start` (the beginning of `entry.asm`)

---

### 4.6 `kernel/Makefile`

**Purpose:** Builds the kernel and produces a bootable floppy disk image.

**Variables:**

| Variable | Value | Purpose |
|----------|-------|---------|
| `AS` | `nasm` | Assembler |
| `QEMU` | `qemu-system-x86_64` | Emulator |
| `ASFLAGS` | `-f bin` | Flat binary output format |
| `BOOT_SRC` | `boot/boot.asm` | Boot sector source |
| `BOOT_BIN` | `boot/boot.bin` | Boot sector output |
| `ENTRY_SRC` | `boot/entry.asm` | Kernel entry source |
| `ENTRY_BIN` | `boot/entry.bin` | Kernel entry output |
| `IMG` | `disk.img` | Final disk image |

**Targets:**

| Target | Prerequisites | Action |
|--------|---------------|--------|
| `all` | `$(IMG)` | Build everything |
| `$(BOOT_BIN)` | `$(BOOT_SRC)` | Assemble boot sector |
| `$(ENTRY_BIN)` | `$(ENTRY_SRC)` | Assemble kernel entry |
| `$(IMG)` | `$(BOOT_BIN)`, `$(ENTRY_BIN)`, `make_disk.ps1` | Combine into disk image via PowerShell script |
| `run` | `$(IMG)` | Boot in QEMU with serial output to stdio |
| `debug` | `$(IMG)` | Boot in QEMU with GDB stub (`-s -S`) |
| `clean` | — | Remove binaries, images, logs, test artifacts |

**QEMU options:**
- `-machine q35 -cpu qemu64` — Modern chipset, 64-bit CPU
- `-drive file=disk.img,format=raw,if=floppy` — Floppy disk image
- `-serial stdio` — Serial output to terminal
- `-no-reboot -no-shutdown` — Don't reboot/shutdown on triple fault

---

### 4.7 `kernel/make_disk.ps1`

**Purpose:** PowerShell script that combines the boot sector and kernel binary into a floppy disk image.

**Parameters:**

| Parameter | Type | Purpose |
|-----------|------|---------|
| `$BootBin` | `string` (mandatory) | Path to `boot/boot.bin` |
| `$EntryBin` | `string` (mandatory) | Path to `boot/entry.bin` |
| `$OutputImg` | `string` (mandatory) | Path to output `disk.img` |

**Algorithm:**
1. Reads `boot.bin` and `entry.bin` as byte arrays.
2. Calculates sectors needed for entry: `ceil(entry.Length / 512)`.
3. Pads entry to sector boundary with zeros.
4. Allocates image: `512 + padded.Length` bytes.
5. Copies boot sector to offset 0.
6. Copies padded entry to offset 512.
7. Writes image to disk.

**Output:** Prints `"Disk image: <path> (<size> bytes, <sectors+1> sectors)"`.

---

## 5. Build Instructions

### 5.1 Prerequisites

| Tool | Version | Purpose |
|------|---------|---------|
| MinGW-w64 GCC | via MSYS2 ucrt64 | Hosted C compiler |
| NASM | 2.16.03 (or 3.02) | Assembler for kernel |
| QEMU | 10.1.0 (or 11.1.4) | Kernel emulator |
| `make` / `mingw32-make` | via MSYS2 | Build automation |

### 5.2 Hosted Launcher (Milestone 1)

```powershell
cd "D:\Operating System\MiniOS"

# Build
mingw32-make all

# Clean (may need manual .o deletion under some shells)
mingw32-make clean
# Or manually: del system\runtime\manager\*.o runtime-tests\*.o launcher.exe

# Run Java test
.\launcher.exe runtime-tests/java/Hello.java

# Run Node.js test
.\launcher.exe runtime-tests/node/hello.js

# Or via Makefile targets
mingw32-make run-java
mingw32-make run-node
```

**Expected output (Java):**
```
MiniOS Launcher
  file:     runtime-tests/java/Hello.java
  format:   Java source (.java)
  runtimes: 2 registered
     - java     available [java]
     - node     available [node]

Hello from Java!
Running on MiniOS development environment.

launcher: application exited with code 0
```

**Expected output (Node.js):**
```
MiniOS Launcher
  file:     runtime-tests/node/hello.js
  format:   Node.js source (.js)
  runtimes: 2 registered
     - java     available [java]
     - node     available [node]

Hello from Node.js!
Running on MiniOS development environment.

launcher: application exited with code 0
```

### 5.3 Native Kernel (Milestone 2)

```powershell
cd "D:\Operating System\MiniOS\kernel"

# Build disk image
mingw32-make all

# Run in QEMU (serial output)
mingw32-make run

# Run with GDB for debugging
mingw32-make debug
# Then in another terminal: x86_64-elf-gdb -ex "target remote localhost:1234"

# Clean
mingw32-make clean
```

**Expected QEMU output:**
```
MPL MiniOS Kernel v0.1 (Milestone 2, Step 1)
  Entered long mode successfully. 64-bit kernel running.
  Halting...
```

- `M` = real mode reached
- `P` = protected mode reached
- `L` = long mode reached

---

## 6. API Reference Summary

### Hosted Launcher API

```
minios_status_t:  OK=0, NOT_FOUND=-1, UNSUPPORTED=-2, LAUNCH_FAILED=-3, INVALID_ARG=-4
app_format_t:     UNKNOWN=0, JAVA_SOURCE=1, JAVA_JAR=2, NODE_SOURCE=3, NODE_PACKAGE=4

runtime_t { name, display_name, executable, install_path, available }

detect_format(filename) → app_format_t
format_name(fmt) → const char *
is_java_format(fmt) → int
is_node_format(fmt) → int

runtime_init(runtimes, max_count) → int
runtime_find(name) → runtime_t *
runtime_is_available(name) → int
runtime_executable(name) → const char *
runtime_detect_all() → int

launch_application(filename, args[], arg_count) → int (exit code or negative error)
launch_java(filename, args[], arg_count, rt) → int
launch_node(filename, args[], arg_count, rt) → int
```

### Kernel API (Step 1)

```
kernel_main() → noreturn (halts forever)
serial_init() → void
serial_putc(char) → void
serial_puts(const char *) → void
outb(port, value) → void
inb(port) → uint8_t
```

---

## 7. Verified Test Results

| Test | Command | Result |
|------|---------|--------|
| Java source launch | `.\launcher.exe runtime-tests/java/Hello.java` | Exit 0 ✅ |
| Node.js launch | `.\launcher.exe runtime-tests/node/hello.js` | Exit 0 ✅ |
| Node.js with args | `.\launcher.exe runtime-tests/node/hello.js foo bar` | Exit 0, args passed ✅ |
| Unknown format | `.\launcher.exe runtime-tests/java/Hello.xyz` | "unknown file format", exit 1 ✅ |
| Missing file | `.\launcher.exe runtime-tests/node/nonexistent.js` | Captures node's exit code 1 ✅ |
| Kernel boot | QEMU with disk.img | "MPL ... Kernel running" ✅ |

---

## 8. Design Decisions & Rationale

| Decision | Rationale |
|----------|-----------|
| Component separation (format_detector / runtime_manager / application_launcher) | Each has single responsibility; easy to test and port individually. |
| `java Hello.java` source-file mode for `.java` | Modern JDKs (11+) support launching source files directly without `javac`. Simpler pipeline. |
| `java -jar` for `.jar` | Standard way to execute JAR files. |
| `_spawnvp(_P_WAIT, ...)` on Windows | Simple synchronous process spawn with exit code capture. No complex Win32 API needed. |
| PATH-based runtime detection | Works on hosted Windows without registry scanning. Will be replaced by MiniOS-native registry in kernel. |
| Static `g_runtimes` registry + caller array mirror | `runtime_init` populates both so `runtime_find` works independently of caller's array. |
| Separate 32-bit and 64-bit GDT code segments | A 64-bit code descriptor (L=1) cannot be used for initial protected-mode entry. Need separate 32-bit segment first. |
| Floppy disk image for kernel boot | Simplest reliable way to load a multi-sector binary via BIOS int 0x13. |
| QEMU serial port for kernel output | No VGA driver yet; serial is the earliest available debug output. |

---

## 9. Known Limitations

| Limitation | Impact | Planned fix |
|------------|--------|-------------|
| No `x86_64-elf` cross-compiler | `kernel.c` cannot be compiled/linked yet | Install cross-compiler; integrate C code |
| Kernel is 100% NASM assembly | Limited to what's written in asm | Add C subsystems after toolchain available |
| No VGA/framebuffer driver | Serial port is only output | Add VGA text mode driver |
| No interrupt descriptor table (IDT) | No exception/interrupt handling | Implement IDT, PIC, exceptions |
| No memory management | No paging beyond identity-mapped 2MB | Implement page allocator, full paging |
| No process scheduler | Single-threaded halt loop | Implement PCB, context switch, scheduler |
| No filesystem | Cannot load programs from disk | Implement VFS, initramfs |
| `clean` target uses `del` (Windows-specific) | May fail under MSYS2 shell | Use `rm -f` or PowerShell cleanup |

---

## 10. Future Roadmap (Milestone 2+)

### Phase 1: Kernel Foundation (✅ Done)
- [x] Boot sector → protected mode → long mode
- [x] Minimal GDT (null, 32-bit code, 64-bit code, data)
- [x] Minimal paging (identity-map first 2MB)
- [x] Serial port (COM1) driver
- [x] Disk image build + QEMU boot

### Phase 2: Core Subsystems
- [ ] Memory management: physical page allocator, kernel heap (kmalloc/kfree)
- [ ] Interrupts: IDT setup, exception handlers, PIC remapping
- [ ] Timer: PIT or HPET, timer interrupts
- [ ] Process management: PCB, process creation, context switch
- [ ] Multithreading: thread creation, scheduler (round-robin)
- [ ] System calls: syscall handler, dispatch table, basic syscalls (read, write, exit)

### Phase 3: Drivers & Filesystem
- [ ] Keyboard driver (PS/2 or USB)
- [ ] VGA text mode driver
- [ ] Storage: ATA/IDE or AHCI driver
- [ ] Filesystem: VFS layer, initramfs, FAT or ext2

### Phase 4: Native Runtimes
- [ ] Integrate OpenJDK (JVM) as native MiniOS component
- [ ] Integrate Node.js / V8 / libuv as native MiniOS component
- [ ] Replace PATH detection with MiniOS-native runtime registry
- [ ] Launch .java/.jar/.js from MiniOS filesystem

---

## 11. Appendix: File Index

### Hosted Launcher (10 files)

| File | Lines | Purpose |
|------|-------|---------|
| `Makefile` | 41 | Build system |
| `.gitignore` | 3 | Ignore build artifacts |
| `system/abi/minios_types.h` | 40 | Shared types/status codes |
| `system/runtime/manager/format_detector.h` | 24 | Format detection API |
| `system/runtime/manager/format_detector.c` | 67 | Format detection implementation |
| `system/runtime/manager/runtime_manager.h` | 33 | Runtime management API |
| `system/runtime/manager/runtime_manager.c` | 163 | Runtime management implementation |
| `system/runtime/manager/application_launcher.h` | 34 | Application launch API |
| `system/runtime/manager/application_launcher.c` | 150 | Application launch implementation |
| `runtime-tests/launcher.c` | 56 | Test driver / main |
| `runtime-tests/java/Hello.java` | 6 | Java test app |
| `runtime-tests/node/hello.js` | 2 | Node.js test app |

### Native Kernel (9 files)

| File | Lines | Purpose |
|------|-------|---------|
| `kernel/Makefile` | 62 | Kernel build system |
| `kernel/make_disk.ps1` | 26 | Disk image creation |
| `kernel/linker.ld` | 49 | Linker script |
| `kernel/kernel.c` | 92 | C kernel (pending toolchain) |
| `kernel/boot/boot.asm` | 65 | Stage-1 boot sector |
| `kernel/boot/entry.asm` | 316 | Kernel entry + serial driver |
| `kernel/boot/test_pm.asm` | — | Protected mode test (artifact) |
| `kernel/boot/test_lm.asm` | — | Long mode test (artifact) |
| `kernel/memory/` | — | Reserved |
| `kernel/interrupts/` | — | Reserved |
| `kernel/process/` | — | Reserved |
| `kernel/syscall/` | — | Reserved |
| `kernel/drivers/` | — | Reserved |
| `kernel/fs/` | — | Reserved |

---

*End of documentation.*