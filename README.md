# locationd

`locationd` is a Qt 6 location daemon for NemoMobile providing a GeoClue 1-compatible D-Bus API (with an optional GeoClue 2 compatibility layer). It aggregates location data from provider plugins and exposes position, satellite, velocity, address, and reverse-geocoding interfaces to clients (including Qt Positioning).

## Components

- **`locationd`** (`daemon/`) – base service (`org.nemomobile.location`).
- **`master`** (`master/`) – GeoClue Master service (`org.freedesktop.Geoclue.Master`) that creates per-client objects and serves location data.
- **`liblocation`** (`lib/`) – core library: plugin manager, D-Bus adaptors, client/resolver logic, authorization, optional power management.
- **`locationd-agent`** (`agent/`) – user-session authorization agent that shows a notification asking to allow/deny location access.
- **Plugins** (`plugins/`) – location and reverse-geocoding providers.

## Building

Requirements: CMake (>= 3.22), C++20, Qt 6 (Core, DBus, Network, Positioning), Nemo notifications library for the agent (`nemonotifications-qt6`).

```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
```

Optional CMake options:

- `-DENABLE_MCE_DSME=ON` – enable MCE/DSME power management integration (pauses/resumes providers based on display/device state).
- `-DENABLE_GEOCLUE2=ON` – enable the GeoClue 2 compatibility layer.

## Installation

```bash
sudo cmake --install .
```

Installs binaries, libraries, plugins (`/usr/lib/locationd/plugins`), D-Bus service/config files, and systemd units.

## Running (development)

```bash
export LOCATIOND_PLUGIN_PATH=$PWD/plugins
export LD_LIBRARY_PATH=$PWD/lib
./master/master
```

Run the authorization agent in a user session if interactive permission prompts are desired:

```bash
./agent/locationd-agent
```

## Plugins

Location providers (`ILocationProvider`):

- **gps** – NMEA over serial device.
- **geoip** – coarse location from the IP address, asked from the geolocate service below over HTTPS.
- **ofono** – cellular-based location (oFono serving cell).
- **wifi** – Wi-Fi-based location (BSSIDs from connman).

The geoip, ofono and wifi plugins ask an Ichnaea (MLS) compatible geolocate service, by default
[beaconDB](https://beacondb.net/) at `https://api.beacondb.net/v1/geolocate`. The key `online\url` in the
`[location]` group of `/var/lib/location/location.conf` (`LOCATIOND_SETTINGS_FILE`) sets another service.

Reverse geocoding (`IReverseGeocodeProvider`):

- **reversegeocode** – OpenStreetMap/Nominatim-based reverse geocoding.

Plugins are loaded from `/usr/lib/locationd/plugins` by default (override with `LOCATIOND_PLUGIN_PATH`).

## Configuration

### GPS plugin (`/etc/locationd/gps.conf`, override with `LOCATIOND_GPS_CONFIG`)

INI keys:

- `device` – serial device path (default `/dev/ttyACM0`)
- `wakeupCommand` – command sent on activation (`\r`, `\n` escapes supported)
- `sleepCommand` – command sent on deactivation
- `handlesSuplInternally` – set to `true` if the GNSS/modem stack handles SUPL itself; generic SUPL client will not inject assistance data (default `false`)
- `allowAssistanceInjection` – allow writing assistance payloads to the GPS device (default `true`; automatically disabled if device is opened read-only)

### UBX assistance plugin (`/etc/locationd/ubx.conf`, override with `LOCATIOND_UBX_CONFIG`)

Separate `IAgpsAssistance` plugin for u-blox devices. It receives assistance payloads from the AGPS/SUPL flow and injects them into a configured device.

- `device` – target device path (default `/dev/ttyACM0`)
- `allowAssistanceInjection` – enable/disable injection (default `true`)
- `assistanceInjectionFormat` – `ubx` (default) or `raw`
- `ubxClass` / `ubxId` – UBX class/id used when wrapping non-UBX assistance payload in `ubx` mode (default `0x13` / `0x00`)
- `seedTime` – send UBX-MGA-INI-TIME_UTC time seed before assistance injection (default `true`)

Note: if `ubx` plugin is used for the same GNSS device as `gps` plugin, disable raw injection in `gps.conf` (`allowAssistanceInjection=false`) to avoid double injection.

### AGPS/SUPL (`/etc/locationd/agps.conf`, override with `LOCATIOND_AGPS_CONFIG`)

Generic SUPL client wiring. Device-specific assistance injection is implemented by plugins implementing `IAgpsAssistance`.

INI keys:

- `enabled` – enable SUPL assistance requests (default `true`; nothing is sent while `suplHost` is empty)
- `suplHost` – SUPL server host (default: empty; example below uses OpenAGPS)
- `suplPort` – SUPL server port (default `7275`)
- `useTls` – use TLS connection (default `true`)
- `caCertificatesPath` – optional CA certificate(s) path for TLS validation
- `setIdType` – optional SET identity type: `ipv4`, `ipv6`, or `imsi`
- `setId` – optional SET identity value (IPv4 dotted string, hex for IPv6, or IMSI hex/string)
- `timeoutMs` – SUPL request timeout in milliseconds (default `20000`)
- `maxRetries` – transient retry count after timeout/socket failure (default `1`)
- `retryDelayMs` – delay between retries in milliseconds (default `2000`)
- `minRequestIntervalMs` – minimum interval between assistance requests (default `30000`)
- `assistanceTtlMs` – skip new requests while last injected assistance is younger than this TTL (default `0`, disabled)
- `cellType` – LocationId cell type (`lte`, default `lte`)
- `mcc`, `mnc`, `cellId`, `physCellId`, `tac` – optional LTE cell identity fields used in SUPL START/POSINIT
- `requestAlmanac`, `requestUtcModel`, `requestIonosphericModel`, `requestDgpsCorrections`, `requestReferenceLocation`, `requestReferenceTime`, `requestAcquisitionAssistance`, `requestRealTimeIntegrity`, `requestNavigationModel` – requested assistance data flags (default `true`)

Example:

```ini
enabled=true
suplHost=supl.openagps.net
suplPort=7275
useTls=true
caCertificatesPath=/etc/ssl/certs/ca-certificates.crt
```

The settings UI overrides `enabled`, `suplHost`, `suplPort` and `useTls` with the keys `agps\enabled`, `agps\host`,
`agps\port` and `agps\tls` in the `[location]` group of `/var/lib/location/location.conf`
(`LOCATIOND_SETTINGS_FILE`). locationd follows changes of that file without a restart.

### Authorization (allow/deny)

If no rules exist, access is allowed by default. When rules are present, callers must be explicitly allowed. Decisions can be persisted per-app.

- `LOCATIOND_ALLOWLIST` / `/etc/locationd/allowlist`
- `LOCATIOND_ALLOWLIST_DIR` / `/etc/locationd/allowlist.d/*.conf`
- `LOCATIOND_DENYLIST` / `/etc/locationd/denylist`
- `LOCATIOND_DENYLIST_DIR` / `/etc/locationd/denylist.d/*.conf`

Entries are matched against D-Bus caller name, executable name, or PID. An empty `*.conf` file allows/denies by its basename.

### Authorization agent

`locationd-agent` registers on the session bus and implements `org.freedesktop.Geoclue.Master.AuthorizationAgent`. When a client is not explicitly allowed/denied, the master requests authorization and the agent shows a notification with **Allow once**, **Allow always**, and **Disallow**. “Always” decisions are written to the allow/deny drop-in directories.

### Reverse geocoding

- `LOCATIOND_REVERSE_GEOCODE_URL` – override endpoint (default: `https://nominatim.openstreetmap.org/reverse`)

## D-Bus interfaces

**GeoClue 1 (session bus)**

- Master: `org.freedesktop.Geoclue.Master` on `/org/freedesktop/Geoclue/Master` (`Create`, `RegisterAuthorizationAgent`, `UnregisterAuthorizationAgent`).
- Per-client interfaces: `org.freedesktop.Geoclue`, `org.freedesktop.Geoclue.MasterClient`, `org.freedesktop.Geoclue.Position`, `org.freedesktop.Geoclue.Address`, `org.freedesktop.Geoclue.Satellite`, `org.freedesktop.Geoclue.Velocity`, `org.freedesktop.Geoclue.ReverseGeocode`.

**GeoClue 2 (optional, session bus, `-DENABLE_GEOCLUE2=ON`)**

- Manager: `org.freedesktop.GeoClue2.Manager` on `/org/freedesktop/GeoClue2/Manager` (`GetClient`, `InUse`, `AvailableAccuracyLevel`).
- Client: `org.freedesktop.GeoClue2.Client` (`Start`, `Stop`, `Location`, `DesktopId`, `RequestedAccuracyLevel`, `DistanceThreshold`, `LocationUpdated`).
- Location: `org.freedesktop.GeoClue2.Location` (`Latitude`, `Longitude`, `Accuracy`, `Altitude`, `Speed`, `Heading`).

## Tests

```bash
cd build
ctest
# or
../test/test_allowed.sh $PWD
```

## License

LGPL-2.1-or-later (see source file headers).
