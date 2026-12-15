# 960QFG hardware test review

Reviewed driver 0.2.0 at a1ef772 and 0.2.1 at 35db3c8. Keep the laptop on
the stock kernel. No evidence of enrollment or a custom module load was
provided. The temporary builds alone require no rollback.

## Ubuntu 26.04 amd64

The [Ubuntu archive](https://launchpad.net/ubuntu/+source/linux-meta)
reported 7.0.0-48.48 in Updates and Security for both generic and
HWE 26.04. This is the tested release. 7.0.0-57.57 appeared only in
Proposed. HWE edge in Updates was 7.0.0-44.44. No testing pocket was enabled.

The alternative signed OEM image was 7.0.0-1022.22. We extracted the
[OEM modules package](https://archive.ubuntu.com/ubuntu/pool/main/l/linux-oem-7.0/linux-modules-7.0.0-1022-oem_7.0.0-1022.22_amd64.deb)
without installing it. In objdump -dr output for ov02c10.ko, the call to
clk_get_rate is followed at 0x8a4 by a comparison with 0x124f800
(19,200,000). Only equality branches past the error path. This build
also rejects 26 MHz. Recheck future stable updates before a custom load.

## Stock topology before project module loading

On Ubuntu 26.04.1, v4l-utils 1.32.0-2ubuntu1 reported one IPU6 media
controller at /dev/media0. Each of four CSI-2 receivers had eight
capture links, all disabled, and zero routes. No sensor entity or
incoming sensor link appeared. The 32 capture nodes are IPU6 outputs.
They do not identify the physical camera port. libcamera 0.7.0 reported
"No sensor found for /dev/media0" and returned an empty list.

After an approved load, first check the I2C driver link for gb3_ov02c10,
then inspect the graph for an ov02c10 entity linked to a CSI-2 receiver.
Derive the port from that link before selecting a capture node. A missing
entity requires checking the probe log before attempting stream setup.

Version 0.3.1 uses the sensor model as the media entity prefix and exports
orientation and rotation when supplied by firmware. The module name stays
gb3_ov02c10. These changes have not been tested on the physical laptop.

## Version 0.3.0 V4L2 candidate

The physical 960QFG built commit `1635f5e` with GCC 15.2.0 and reported
module version 0.3.0 and vermagic `7.0.0-48-generic SMP preempt mod_unload modversions`.
Eight clock checks, 20 probe paths, four mode combinations and 884 short-write
cases passed in simulation. Kbuild warned about compiler naming and pahole
versions and skipped BTF without vmlinux. The module was neither installed
nor loaded. The laptop lacked media-ctl, v4l2-ctl and cam at build time.

The original module now handles V4L2 stream requests. The driver uses
managed handles over the device lifetime and blocks subsequent power-up
after a failed regulator disable for the lifetime of that instance.
This does not resolve a stuck physical rail or an outstanding regulator
reference on detach. Avoid repeated probe attempts and suspend while
testing. No live hardware test has been performed with this version.

The mock harness runs the sensor power, identification and register
functions, including short transfers at each startup write. It does
not exercise V4L2 registration, the bridge, CSI-2 reception or capture.

## Version 0.2.1 build candidate

The 960QFG passed all 28 checks in the 35db3c8 build package and linked
0.2.1 with vermagic `7.0.0-48-generic SMP preempt mod_unload modversions`.
Both compiler names reported the same GCC 15.2.0 build. Kbuild warned
about the pahole version and skipped BTF because vmlinux was unavailable.
No module was installed or loaded.

Use `bash tools/supply-map.sh` to inspect camera entries in the kernel
[regulator supply map](https://github.com/torvalds/linux/blob/v7.0/drivers/regulator/core.c#L6107-L6119).
This only reads an existing debugfs file. Multiple supply names can map
to one regulator. No matching entries does not rule out other mappings.
This inventory cannot demonstrate electrical state or safe shutdown.

On the 960QFG running 7.0.0-48-generic, the filtered map contained:

```text
INT3472:01-avdd -> i2c-OVTI02C1:00.AVDD
INT3472:01-avdd -> i2c-OVTI02C1:00.avdd
```

The [INT3472 provider](https://github.com/torvalds/linux/blob/v7.0/drivers/platform/x86/intel/int3472/clk_and_regulator.c#L195-L226)
registers both names for the same regulator. Request lowercase avdd once.
The map did not show sensor-specific dovdd or dvdd entries. Their physical
wiring and runtime lookup results remain unknown. Keep both requests
pending stronger evidence. Do not alias them to avdd or force any rail on.

Run `bash tools/build-check.sh` without sudo. It runs eight clock checks
and 20 simulated probe paths before building. No module is loaded.

The candidate enables dovdd, avdd and dvdd sequentially and unwinds only
successful enables in reverse order. A disable failure no longer causes
bulk rollback to re-enable earlier rails. The probe logs each failure,
retains the first error and reports identification only after clean teardown.
The tests cover all seven nonempty combinations of stuck supplies.

Keep hardware testing paused. Actual sequencing on this board is unverified.
A failed disable may leave an enable reference outstanding at bulk free.
The [regulator core](https://github.com/torvalds/linux/blob/v7.0/drivers/regulator/core.c#L3037-L3085)
can also return an error after consuming a reference. Blind retries risk
unbalanced disables. The mock tests do not establish safe hardware recovery.

## Historical review of 0.2.0

The original eight-path harness modeled rails remaining enabled on a
failed disable. It characterized a risk, not a hardware result.

- DMI, adapter capabilities and the exact clock rates are checked before
  GPIO changes. The first hardware side effect is requesting reset asserted.
  Supply acquisition can still fail after that. Managed release does not
  establish that firmware restored the original GPIO state.
- The supply names and clock, rail and reset order agree with the
  [Linux 7.0 sensor driver](https://github.com/torvalds/linux/blob/v7.0/drivers/media/i2c/ov02c10.c#L607-L665).
  Clock enable failure frees rail handles. Bulk enable failure relies on
  regulator core rollback before the clock is stopped. Neither case
  demonstrates correct physical voltages or reset polarity on this board.
- A combined two-message transfer selects register 0x300a and reads two
  bytes. Negative errors propagate, short transfers return EIO and an
  unexpected ID returns ENODEV. All three paths request reset and power down.
- **Unresolved shutdown failure.** If bulk disable fails, the
  [regulator core](https://github.com/torvalds/linux/blob/v7.0/drivers/regulator/core.c#L5100-L5140)
  can re-enable rails. The driver logs this, stops the clock and frees
  handles even though enables may remain outstanding. The earlier ID success
  message is insufficient evidence of clean shutdown. Before a live trial,
  address outstanding enable ownership and test failure paths with mocks.
  Never force-disable shared supplies.
- Success keeps the client bound and reset requested. There is no streaming
  or runtime PM implementation. No automatic alias is exported. Do not
  displace an existing driver. Keep any later approved trial transient.

## Recovery by state

The laptop completed the USB signing workflow at ee9a145. The first
attempt stopped at USB selection. The second used the same unsigned
module digest and passed CMS verification. No enrollment or load occurred.
The certificate and its fingerprint remain outside version control.

Before any approved enrollment, eject the USB, compare the local DER
certificate SHA256 with the signing output and check for pending imports
with `sudo mokutil --list-new`. Stop on any unrelated request. Record
the public certificate fingerprints locally for comparison in MokManager.
After enrollment, use `mokutil --test-key` on the same saved DER path
even if a different kernel has booted. Check the running release before
considering a module built for an earlier kernel.

The project USB workflow only signs. Its public certificate is
`$HOME/.local/share/gb3-camera/<kernel-release>/module.der`. Never use the
shared Ubuntu certificate in step 4 to revoke the USB certificate. If the
project certificate is later enrolled, use its own saved DER file and
verify its fingerprint before any deletion request.

1. Follow the [owner checklist](960QFG-onay.txt). Keep a trusted Ubuntu
   recovery USB and an independent copy of the instructions available.
2. With no changes, do nothing. If only a key pair was generated, leave
   the files protected. Do not erase a possibly shared Ubuntu key.
3. If an import is pending, inspect `sudo mokutil --list-new` locally.
   Only if all pending imports belong to this trial and the owner wants
   to cancel them, use `sudo mokutil --revoke-import` and check again.
   Otherwise decline enrollment and ask the owner to review the queue.
4. If already enrolled, a reboot alone does not remove trust. Compare
   `sudo mokutil --list-enrolled` with the saved fingerprint and the
   certificate on disk. Check for other dependent modules first. Only
   for a verified, exclusively project-owned certificate, with separate
   approval, request `sudo mokutil --delete /var/lib/shim-signed/mok/MOK.der`.
   Review the matching deletion in MokManager on reboot and check enrollment
   again. Never reset the entire MOK list. See [mokutil](https://manpages.ubuntu.com/manpages/resolute/man1/mokutil.1.html).
5. After a later transient test, stop on a power error. Save work, shut
   down normally and start the stock Ubuntu entry. If boot fails, choose
   a known working kernel under GRUB Advanced options or use the recovery
   USB. Check `test ! -d /sys/module/gb3_ov02c10` and `mokutil --sb-state`.
   Do not repeat the probe on a failed shutdown. If Windows requests
   recovery, match the key ID with the owner's backup. Never clear the TPM.
