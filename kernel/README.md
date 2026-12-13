# Experimental N++ freestanding kernel example

**Author and maintainer:** [fanxcz](https://github.com/fanxcz)

This directory contains a small x86-64 freestanding example built with the compiler's kernel target. It is separate from the normal hosted executable toolchain and should be treated as an experimental demonstration, not as a general-purpose operating-system development kit.

The kernel path is specific to x86-64. It does not provide a hosted standard library, libc, a normal process environment, or the same runtime services as desktop N++ applications.

## Sources and helper scripts

| Path | Purpose |
|---|---|
| hello.npp | Freestanding example program |
| run-kernel.sh | Linux/QEMU launcher |
| run-kernel.ps1 | Windows/PowerShell/QEMU launcher |
| build-iso.sh | Helper for GRUB2 ISO creation |

## Build outline

A local N++ build and QEMU are required. The exact kernel target and boot support must be checked against the compiler version being used.

~~~sh
npp build kernel/hello.npp -o build/hello.elf --target kernel --backend native
qemu-system-x86_64 -kernel build/hello.elf -display none -serial stdio
~~~

For a GRUB2 boot image, install the GRUB rescue-image tools and use the helper script after checking its variables and output paths.

## Scope and limitations

The example uses low-level boot and serial/VGA behavior. It is not a portable target: Windows, macOS, ARM64, Android, iOS, and WebAssembly are not implied by this directory. QEMU and bootloader behavior must be validated on the actual host setup.

No test count or boot verification is asserted in this README. Record a successful run only together with the host OS, QEMU version, boot mode, and observed output.
