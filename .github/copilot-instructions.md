# Copilot Instructions for SleepSensor (ESP32-C6 Matter ICD)

Use these project-specific notes to be immediately productive in this ESP-IDF + esp-matter codebase.

## Big Picture
- Device: ESP32-C6 Matter-over-Thread Sleep Sensor (ICD/SED).
- Entry point: [app/main/app_main.cpp](app/main/app_main.cpp) sets up Matter node, endpoints, OTA, and starts a FreeRTOS task.
- Driver: [app/main/app_driver.h](app/main/app_driver.h) and [app/main/app_driver.cpp](app/main/app_driver.cpp) read the internal temperature sensor via ESP-IDF APIs.
- Matter model: Created in `create_matter_data_model()` using esp-matter helpers; temperature endpoint built with `temperature_sensor::create()` and values updated via `attribute::update()`.
- Low power: ICD timing and Thread role configured in [app/sdkconfig.defaults](app/sdkconfig.defaults).

## Build & Run
- Dev Container provides `ESP_MATTER_PATH` and ESP-IDF; prefer VS Code tasks:
  - Set target: task "IDF: Set Target esp32c6"
  - Build: task "IDF: Build"
  - Flash/monitor: tasks "IDF: Flash", "IDF: Monitor", or "IDF: Flash + Monitor"
  - Config: task "IDF: Menuconfig"
- CLI (inside container):
  - `cd /workspaces/SleepSensor/app && source /opt/esp/idf/export.sh`
  - `idf.py set-target esp32c6 && idf.py build`
  - `idf.py -p ${config:idf.port} flash monitor`
- OTA image: See task "IDF: Generate Matter OTA Image"; output at `app/build/sleep_sensor.ota`.

## Key Files & Dependencies
- Build root: [app/CMakeLists.txt](app/CMakeLists.txt) includes esp-matter via `ESP_MATTER_PATH` and IDF `project.cmake`.
- Component: [app/main/CMakeLists.txt](app/main/CMakeLists.txt) registers sources and enables C++17.
- IDF component deps: [app/main/idf_component.yml](app/main/idf_component.yml) pins esp-matter and shared example components.
- Matter project config: [app/main/CHIPProjectConfig.h](app/main/CHIPProjectConfig.h) sets vendor/product IDs, OTA flags, ICD timing, and transport enables (Thread only).
- Partitions: [app/partitions.csv](app/partitions.csv) defines `ota_0`, `ota_1`, and `otadata` for OTA.
- Defaults: [app/sdkconfig.defaults](app/sdkconfig.defaults) sets Thread (MTD/SED), ICD timings, OTA, logging, and target.

## Patterns To Follow
- esp-matter data model:
  - Create a node with `node::create(...)` and callbacks `app_attribute_update_cb` and `app_identification_cb` in [app/main/app_main.cpp](app/main/app_main.cpp).
  - Add endpoints using esp-matter helpers (e.g., `temperature_sensor::create(...)`), store endpoint IDs in file-scoped `uint16_t`.
  - Update attributes with `attribute::update(endpoint_id, ClusterId, AttributeId, &val)` and esp-matter value factories like `esp_matter_nullable_int16(...)`.
- FreeRTOS tasks:
  - Poll sensors in a dedicated task (see `temperature_sensor_task()`), convert to Matter units (Temperature Measurement uses 0.01°C, so `int16_t` of Celsius*100).
- Logging: Use `ESP_LOGI/W` with a consistent tag; keep logs informative for commissioning and telemetry.
- Conditional features:
  - Wrap OTA initialization with `#if CONFIG_ENABLE_OTA_REQUESTOR` guards to respect sdkconfig.

## Common Changes (Examples)
- Add a new sensor cluster:
  - Extend `create_matter_data_model()` with the appropriate endpoint helper, store its ID, and periodically update the cluster attribute from a new driver.
  - Include needed IDF components in [app/main/CMakeLists.txt](app/main/CMakeLists.txt) and [app/main/idf_component.yml](app/main/idf_component.yml) if new peripherals are used.
- Adjust ICD behavior:
  - Edit `CONFIG_ICD_*` values in [app/sdkconfig.defaults](app/sdkconfig.defaults) (slow/fast poll intervals, active/idle durations).
- Commissioning window and product info:
  - Update `CHIP_DEVICE_CONFIG_*` macros in [app/main/CHIPProjectConfig.h](app/main/CHIPProjectConfig.h) and corresponding `CONFIG_DEVICE_*` defaults in [app/sdkconfig.defaults](app/sdkconfig.defaults).

## Gotchas & Tips
- If build fails with "ESP_MATTER_PATH not set", run inside the dev container; it defines the environment.
- Thread is enabled; Wi-Fi/BLE commissioning is disabled by defaults. Use QR/manual code logged on boot (see monitor output).
- Serial port is referenced via `${config:idf.port}`; ensure VS Code settings point to `/dev/ttyACM0` or your adapter.
- Use `IDF: Clean Build` when changing esp-matter or sdkconfig defaults to avoid stale artifacts.
