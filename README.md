# Samsung Galaxy Book3 Pro 360 camera driver for Ubuntu

Our goal is to capture the first frame from the Samsung 960QFG’s built-in
camera on Ubuntu and make the camera available to desktop applications.
We’re writing an I²C/V4L2 sensor driver for the OV02C10 from scratch and
using the Linux Intel IPU6 Imaging System (ISYS) to transfer frames into memory.

## Hardware

Windows device records confirmed these identifiers on the test laptop.

| Component | Identifier |
|---|---|
| Samsung model | 960QFG |
| OmniVision OV02C10 | ACPI `OVTI02C1` |
| Intel IPU6EP RPL-P | PCI `8086:a75d`, subsystem `144d:c1ca` |
| Intel Control Logic | ACPI `INT3472` |

## Current status

On the 960QFG running Ubuntu 26.04.1 LTS with kernel `7.0.0-48-generic`,
IPU6 detected one camera. Ubuntu's `ov02c10` driver rejected the reported
26 MHz clock before reading the chip ID. The sensor remained unbound.

**Version 0.2.1 is for build testing only.** It accepts 19.2 MHz and
26 MHz for identification and tracks each supply separately. Version
0.2.0 built on the laptop. The revised power sequence still needs review.
Chip ID, CSI-2 lane count and frame capture remain unverified.
See the [clock and build results](docs/960qfg-clock.md).

**Hardware testing is paused.** Review the [power and recovery notes](docs/preflight.md)
and [owner checklist in Turkish](docs/960QFG-onay.txt) before any key enrollment
or module loading.

## Collect a baseline

Boot the Galaxy Book directly into Ubuntu. Before installing or loading
any drivers, run this command from the project directory.

```sh
sh tools/baseline.sh
```

The script runs without root privileges. It does not capture images or
change system settings. Share the output with both developers. A video
device node alone does not confirm that the built-in camera works.

## Build the experimental module

The initial driver targets Linux 6.8 and later and uses the single-argument
I²C `probe` API. Run `bash tools/build-check.sh` without sudo to test the
clock checks with GCC, build against the running kernel, and verify the
kernel release. The script removes the temporary build artifacts.

To keep the compiled module, run the following command with the running
kernel's headers, `make`, and a C compiler installed.

```sh
make -C driver
```

The build produces `driver/gb3_ov02c10.ko` without loading it.

If loaded, the module tries to bind only to an unbound `OVTI02C1` device
on the 960QFG. It uses the supplied 19.2 MHz or 26 MHz clock, the supply
rails, and the reset GPIO if present. It expects to read `0x5602` from
register `0x300a`, then powers the sensor down. If the ID matches, the
module stays bound to the device.

The module does not yet register a V4L2 subdevice or stream images. It has
no ACPI module alias for automatic loading. **Leave the existing driver in
place while collecting the baseline.**

## Development plan

| Phase | ashdizzy · Driver | IskandarovIbrahim · Ubuntu and testing |
|---|---|---|
| 1 | Verify board identifiers and read the sensor ID over I²C | Report kernel details, driver bindings, firmware, and the media graph |
| 2 | Implement the V4L2 subdevice and validate the CSI-2 endpoint and formats | Build against the target kernel and compare with the system driver |
| 3 | Implement power management, exposure, and streaming controls | Capture the first raw frame, test consecutive frames, and retest after resume |
| 4 | Fix board compatibility issues identified during testing | Test libcamera, PipeWire, and desktop applications |

## References

We use the Linux [OV02C10 driver](https://github.com/torvalds/linux/blob/v6.18/drivers/media/i2c/ov02c10.c)
and [IPU bridge](https://github.com/torvalds/linux/blob/master/drivers/media/pci/intel/ipu-bridge.c)
for the initial comparison. The [PCI table](https://github.com/torvalds/linux/blob/master/include/media/ipu6-pci-table.h)
identifies the controller. The [IPU6 ISYS documentation](https://docs.kernel.org/admin-guide/media/ipu6-isys.html)
explains the media graph and how to capture raw frames.

[Developer assignments and handoff notes (Turkish)](docs/handoff.md)
