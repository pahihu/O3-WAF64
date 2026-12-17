Test harness only; not compiled into production WAF. The native ARM64
Mach-O is independently audited and mapped by BBCP's
Check/DarwinArm64/check-linked-macho.py and command-macho-run.c.
Build the latter with the native kernel, platform, bootstrap and the
test-only foreign.c in this directory instead of the production
Darwin/arm64/foreign.c. Build darwin-abi.c as an AArch64 Linux shared
library and set WAF_DARWIN_ABI_SHIM to its absolute path. Use actual
ARM64 Linux unixODBC/SQLite driver for the ODBC witness. See the parent
README for the actual native macOS commands. The adapter is only for
QEMU coverage of the Darwin ABI; it does not establish physical Mac
OS compatibility.
