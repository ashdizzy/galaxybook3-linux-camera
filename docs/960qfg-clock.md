# OV02C10 probe failure on the Samsung 960QFG

The physical laptop running Ubuntu 26.04.1 LTS and kernel
`7.0.0-48-generic` reported the following on the same boot.

```text
ov02c10 i2c-OVTI02C1:00: error -EINVAL: external clock 26000000 is not supported
ov02c10 i2c-OVTI02C1:00: probe with driver ov02c10 failed with error -22
```

IPU6 reported one camera. INT3472:01 was bound to int3472-discrete.
The sensor I²C device had no driver link. The [Linux 7.0 sensor driver](https://github.com/torvalds/linux/blob/v7.0/drivers/media/i2c/ov02c10.c)
checks for 19.2 MHz before reading the chip ID. The project identification
module at `1da645f` also requires 19.2 MHz. Neither sensor identification
nor streaming has been demonstrated. The reported rate is a software value.
The [INT3472 clock provider](https://github.com/torvalds/linux/blob/v7.0/drivers/platform/x86/intel/int3472/clk_and_regulator.c)
can obtain it from the ACPI SSDB buffer.

Run `bash tools/clock-check.sh` on the laptop to check build prerequisites,
Secure Boot state and available camera clock entries. Only the optional
clock summary read may request sudo. A missing entry is inconclusive.

The follow-up on this laptop showed `INT3472:01-clk` at 26,000,000 Hz,
Secure Boot enabled and integrity lockdown active. The running kernel's
build tree contained Makefile, generated autoconf.h and Module.symvers.
GCC 15.2 and GNU Make 4.4.1 were present.

Run `bash tools/build-check.sh` without sudo to check the identification
module against the running kernel. The script builds in a temporary
directory, prints vermagic and removes the temporary copy. Success only
checks compilation and kernel release. It does not test signing, loading,
26 MHz compatibility or capture.

## Physical laptop build result

The source package from commit `96b43e8` passed `tools/build-check.sh` on
the 960QFG. Kbuild compiled and linked `gb3_ov02c10.ko` with `W=1` against
the running Ubuntu kernel's headers. The module reported this vermagic.

```text
7.0.0-48-generic SMP preempt mod_unload modversions
```

Kbuild reported different compiler names (`x86_64-linux-gnu-gcc` and
`gcc`). Both reported Ubuntu GCC 15.2.0-16ubuntu1. Kbuild also reported
pahole versions 131 and 0 and skipped BTF generation because `vmlinux`
was unavailable. These warnings did not prevent linking. The script removed
the temporary build without installing or loading the module.

## Identification module 0.2.0

The revised probe accepts exactly 19,200,000 or 26,000,000 Hz without
changing the supplied rate. Other rates fail before GPIO or regulator
setup. The build check runs eight host-side tests of this decision.
These tests do not exercise I²C. The next hardware milestone is a
confirmed chip ID read at 26 MHz after a separate signed-module review.

On the 960QFG, commit `a1ef772` passed all eight cases and linked version
0.2.0 with vermagic `7.0.0-48-generic SMP preempt mod_unload modversions`.
The same compiler name, pahole and BTF warnings appeared as before.
No module was installed or loaded.

Run `bash tools/signing-check.sh` to check the running kernel's signing
tool and common Ubuntu and DKMS key locations. The script uses sudo to
check file presence and test public certificate enrollment. It never
reads private key contents or changes enrollment. A positive result
does not verify that the key pair matches or guarantee kernel acceptance.
Custom signing paths may exist even if neither default is present.

The target reported Secure Boot enabled and sign-file available. Neither
default path showed a usable key pair. No enrollment has been confirmed.

With the laptop owner's approval, run `bash tools/prepare-mok.sh`
interactively as the desktop user. CREATE generates a local Ubuntu key
pair. ENROLL requests trust for the public certificate on the next boot.
The key can authorize other kernel modules too. Keep credentials and key
files local. Confirm only a matching fingerprint in MokManager. Recheck
with `bash tools/signing-check.sh` after reboot. The preparation script
does not sign, install or load modules, or reboot the computer.

## Streaming work

Review the [26 MHz patch series](https://lists.openwall.net/linux-kernel/2026/10/26/260)
and [earlier PLL changes](https://lists.openwall.net/linux-kernel/2026/09/23/3389)
against Ubuntu's kernel source before choosing a backport. The streaming
configuration must account for the input clock, PLL, link frequency and
pixel rate. Simply removing the frequency check leaves timing unverified.
Coordinate any driver changes with the sensor maintainer.
