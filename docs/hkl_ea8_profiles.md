# HKL-EA8 profiles (3.7.5)

- `hkl_ea8_slave`: base floor controller, Ethernet, RS485, GPIO expanders,
  MY_HOME link, floor heating and system diagnostics. No boiler arbiter or OpenTherm.
- `hkl_ea8_master`: includes the slave profile and adds BOILER_CTRL and OpenTherm.
- `hkl_ea8`: backwards-compatible master alias; still the default environment.

Shared board/features configuration is in `hkl_ea8_base.h`; master includes
`hkl_ea8_slave.h` so base features stay identical. OpenTherm dependency is
restricted to master environments. GPIO15/16 are reserved only by the master.

Existing network configuration, device identity overrides and persisted files
are preserved. MY_HOME role/peers/channels are runtime settings in LittleFS:
build profiles do not overwrite them. Set the slave role to Floor controller
and master role to Heating arbiter in the existing link settings before use.
Do not reuse a master's persisted role blindly when provisioning a slave.

Build with `pio run -e hkl_ea8_slave -e hkl_ea8_master`.
No automatic upload, filesystem replacement or live configuration changes.
