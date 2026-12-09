# Application Submission

Laser Rangefinder {version} measures distances and estimates relative height. [Source](https://github.com/mtoolstec/fz-laser-rangefinder/tree/{sha}/firmware)

{changes}

# Extra Requirements

ZB-LM1A on GPIO UART for ranging. Height and Level require a LIS3DH or QMI8658C on I2C. 3D Dist requires the QMI8658C. Height and 3D Dist start the laser automatically.

# Author Checklist (Fill this out)

- [ ] I've read the [contribution guidelines](https://github.com/flipperdevices/flipper-application-catalog/blob/main/documentation/Contributing.md) and my PR follows them
- [ ] I own the code I'm submitting or have code owner's permission to submit it
- [ ] I have performed a self-review of my own code
- [ ] I have commented my code, particularly in hard-to-understand areas
- [x] I have validated the manifest with `python3 tools/bundle.py --nolint applications/GPIO/flipper_lrf/manifest.yml bundle.zip`

# AI usage disclosure

AI assistance was used for device communication, measurement logic, UI, regression tests and release automation. The app coordinates laser startup and UART readings, samples motion over I2C, computes relative height and two-point distance, and renders the results. Host tests exercise these calculations and device lifecycles with simulated inputs.

# Reviewer Checklist (Don't fill this out, and don't remove it from the template)

- [ ] Bundle is valid
- [ ] There are no obvious issues with the source code
- [ ] I've ran this application and verified its functionality
