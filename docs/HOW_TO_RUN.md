# How to Run ProcLens on Windows

The recommended environment is **MSYS2 UCRT64**. It provides GCC and Make while
allowing Node.js to run the JavaScript syntax and UI renderer checks.

## 1. Install Node.js

Open **Windows PowerShell** and install Node.js:

```powershell
winget install OpenJS.NodeJS.LTS
```

Close and reopen all terminals after installation. Verify Node.js:

```powershell
node --version
npm --version
```

If Node.js is already installed but MSYS2 cannot find it, open UCRT64 and add
the standard Windows installation directory to the terminal session:

```bash
export PATH="/c/Program Files/nodejs:$PATH"
node --version
```

## 2. Install MSYS2 and development tools

If MSYS2 is not installed, download and install it from
[msys2.org](https://www.msys2.org/). Keep the default installation directory,
`C:\msys64`.

Open **MSYS2 UCRT64** from the Windows Start menu. Run:

```bash
pacman -Syu
```

Close and reopen UCRT64 if the terminal asks you to close it. Then run:

```bash
pacman -Syu
pacman -S --needed gcc make
```

Verify the tools:

```bash
gcc --version
make --version
node --version
```

## 3. Open the project

In MSYS2 UCRT64, enter the project directory.

If the project is stored elsewhere, replace the path above with its actual
location.

## 4. Run tests

From the project root:

```bash
make test
```

This builds and runs:

- the C test suite;
- JavaScript syntax checking;
- the UI renderer tests.

A successful run ends with the C tests and UI renderer messages reporting
`PASS`.

## 5. Run the terminal interface

Build and start the CLI:

```bash
make cli
./build/proclens_cli
```

Use the numbered menu to capture processes, generate or load jobs, run
simulations, and compare policies.

Press `Ctrl+C` or select **Exit** to close the CLI.

## 6. Run the web interface

Build and start the local server:

```bash
make server
./build/proclens_server
```

Keep the terminal open and visit:

<http://127.0.0.1:8080>

The server binds only to the local loopback address. Press `Ctrl+C` to stop it.

Building `make cli` does not replace or prevent building `make server`; these
commands create separate executables. Use `make server` whenever you want to
launch the web application again.

## Troubleshooting

### `make` is not recognized

Use **MSYS2 UCRT64**, not Windows PowerShell or Command Prompt. Verify the tool:

```bash
which make
make --version
```

### `gcc` is not recognized

Install or reinstall the compiler in UCRT64:

```bash
pacman -S --needed gcc make
```

### `node` is not recognized

Install Node.js in Windows, reopen UCRT64, and verify:

```bash
node --version
```

If it remains unavailable, explicitly add Node.js to the session:

```bash
export PATH="/c/Program Files/nodejs:$PATH"
node --version
make test
```

### Browser cannot connect

Confirm that `./build/proclens_server` is still running, then open
<http://127.0.0.1:8080>. Do not open `ui/index.html` directly; the C server
serves the interface and API.
