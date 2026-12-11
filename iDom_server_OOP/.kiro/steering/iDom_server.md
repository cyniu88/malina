inclusion: auto
name: iDom_server architecture
description: Odpowiada na pytania o architekturę, kod źródłowy i konfigurację projektu iDom_server_OOP

# Project Context

This document contains technical documentation and context for the iDom_server_OOP C++ project.

## Project Overview

**iDom_server_OOP** is a smart home automation server written in C++20 for Raspberry Pi. It serves as the central hub for home automation, integrating multiple subsystems including lighting control, security systems, HVAC, and MQTT-based device management.

## Key Technologies

- **Language**: C++20
- **Build System**: CMake
- **Platform**: Raspberry Pi (Linux, ARM)
- **Threading**: Custom ThreadPool implementation with Blocking/NonBlocking modes
- **Communication Protocols**: TCP, MQTT, RS-232, 433MHz RFLink, I2C

## Core Components

### Main Subsystems

| Subsystem | Directory | Description |
|-----------|-----------|-------------|
| `HOUSE/` | Smart lighting | Zigbee/Shelly bulb control via MQTT |
| `SATEL_INTEGRA/` | Security system | Satel Integra 32 alarm panel integration |
| `buderus/` | Heating system | Buderus boiler via EMS-ESP/MQTT |
| `recuperator/` | HVAC control | Mechanical ventilation system via MQTT |
| `433MHz/` | RF communication | RFLink protocol for 433MHz devices |
| `CRON/` | Scheduling | YAML-based task scheduling |
| `LCD_c/` | Display | LCD 16x2 I2C controller |
| `MENU/` | Menu system | LCD menu state machine |
| `SerialPi/` | Serial comms | RS-232 communication with Arduino |
| `iDomTools/` | Utilities | MPD client, system info, notifications |

### Library Modules (libs/)

| Library | Purpose |
|---------|---------|
| `ThreadPool/` | Thread pool with configurable size and blocking mode |
| `alarm/` | Internal alarm system (error counters) |
| `circular_buffer/` | Circular buffer for sensor history |
| `config_parser/` | JSON/YAML configuration parser |
| `event_counters/` | Event tracking and statistics |
| `sunrise-sunset/` | Solar event calculation |
| `viberAPI/` | Viber notification client |
| `Statistic/` | Statistical calculations (min/max/avg) |
| `blocking_queue/` | Thread-safe blocking queue |

## Project Structure

```
iDom_server_OOP/
├── src/                          # Main source code
│   ├── main.cpp                  # Entry point
│   ├── iDom_server_OOP.h/.cpp    # Core logic, thread context
│   ├── command/                  # Command pattern implementation
│   │   ├── command.h             # Base command class
│   │   ├── commandhandler*.cpp   # Handler classes (user/root/gateway)
│   │   └── commandClass/         # Concrete command implementations
│   ├── HOUSE/                    # Smart lighting system
│   ├── CRON/                     # Task scheduling
│   ├── SATEL_INTEGRA/            # Alarm system
│   ├── buderus/                  # Heating system
│   ├── recuperator/              # HVAC system
│   └── ...
├── libs/                         # Supporting libraries
├── mqtt_mosquitto/               # MQTT wrapper
├── liquidcrystal_i2c-for-ardupi/ # LCD driver
├── docker/                       # Docker build configs
└── CMakeLists.txt
```

## Configuration

### Main Configuration File

**Path**: `/etc/config/iDom_SERVER/iDom_serverConfig.json`

Key sections:
- `server`: TCP port, IP settings, MQTT broker, database credentials
- `runThread`: Enable/disable subsystems (RFLink, MQTT, CRON, etc.)
- `rs232`: Arduino serial port settings
- `rflink`: RFLink module configuration
- `mqtt_broker`: MQTT broker connection
- `satel_integra`: Alarm panel settings
- `database`: InfluxDB connection
- `recuperation`: HVAC control topics
- `fb_viber`: Viber notification settings

### Thread Context (`thread_context`)

Central context object passed to all threads and handlers:

| Field | Type | Description |
|-------|------|-------------|
| `server_settings` | `CONFIG_JSON*` | Configuration pointer |
| `m_threadPool` | `unique_ptr<ThreadPool>` | Thread pool |
| `mqttHandler` | `unique_ptr<MQTT_mosquitto>` | MQTT client |
| `main_house_room_handler` | `shared_ptr<house_room_handler>` | Lighting controller |
| `main_Rs232` | `unique_ptr<SerialPi>` | Serial port handler |
| `main_RFLink` | `shared_ptr<RFLinkHandler>` | RFLink handler |
| `ptr_buderus` | `shared_ptr<BUDERUS_IF>` | Boiler interface |
| `satelIntegraHandler` | `SATEL_INTEGRA_HANDLER_INTERFACE*` | Alarm panel |
| `m_recuperator` | `unique_ptr<RecuperatorInterface>` | HVAC controller |
| `main_key_menu_handler` | `unique_ptr<KEY_HANDLER_BASE>` | LCD menu |
| `m_keyHandler` | `unique_ptr<iDomKEY_ACCESS>` | Access control |

## Building

### Native Build (Raspberry Pi)

```bash
cmake -S . -B build-native
cmake --build build-native --parallel "$(nproc)"
# Result: ./build-native/iDom_server-CMAKE
```

### Cross-Compile for ARM64 (Docker)

```bash
bash docker/deploy/cross/start.sh
# Result: docker/deploy/cross/build-arm64/iDom_server-CMAKE
```

### Compiler Flags

- `-O3` - Maximum optimization
- `-DNOSSL` - SSL disabled
- C++20 standard

## Communication Protocols

### TCP Protocol (iDom API)

- **Port**: Configurable (default: 12345)
- **Authentication**: RSHash-based (time + key hash)
- **Access Levels**: ROOT, GATEWAY, user
- **Max Connections**: 10
- **Encryption**: Optional XOR with RSHash key

### MQTT Topics

| Direction | Topic | Description |
|-----------|-------|-------------|
| Subscribe | `iDom` | Main topic |
| Subscribe | `iDom-client/buderus/ems-esp/*` | Boiler data |
| Subscribe | `iDom-client/shed/put` | Shed data |
| Subscribe | `<MQTT_SENSOR_TOPIC>` | Recuperator data |
| Publish | `iDom/command` | Server responses |

### RFLink Protocol

Format: `10;<protocol>;<data>;`

Examples:
```
10;PING;  # Ping module
10;NewKaku;ID=12345;SWITCH=1;CMD=ON;  # Control switch
```

## Command Categories

### User-Level Commands

- `test`, `uptime`, `clock`, `hello`, `help`, `ok`
- `log` - Log operations
- `show` - Display info (log, threads, keys)
- `put` - Send data (temperature, influx, recuperator)
- `recuperator` - HVAC control
- `sensor` - Motion sensor history
- `shed` - Shed data management

### ROOT Commands

- `MPD` - Music Player Daemon control
- `light` - Lighting control (bulb/room)
- `iDom` - System commands (speakers, sun info, sysinfo)
- `state` - Object state queries
- `buderus` - Boiler control
- `433MHz` - RF device management
- `ardu` - Arduino data
- `cmd` - Execute Linux commands
- `event` - Event history
- `program` - Version info
- `RS232` - Direct serial commands
- `gateway` - Gateway operations
- `sleep` - Sleep mode
- `iDom close` - Shutdown
- `iDom reload` - Reload config
- `iDom reboot` - Reboot system

## Design Patterns

1. **Command Pattern**: TCP commands as first-class objects
2. **Interface/Abstract Base**: All subsystems use interfaces
3. **Thread Pool**: Custom pool with Blocking/NonBlocking modes
4. **Registry Pattern**: `iDom_API` for object registration
5. **Blocking Queue**: Thread-safe queue for InfluxDB writes
6. **Context Object**: `thread_context` as central state aggregator

## State Management

| State | Description | Exit Code |
|-------|-------------|-----------|
| `CLOSE` | Normal shutdown | 0 |
| `RELOAD` | Soft restart (reload config) | Loop restart |
| `HARD_RELOAD` | Hard process restart | 3 |
| `RASPBERRY_RELOAD` | System reboot | `shutdown -r now` |
| `ERROR` | Error shutdown | 1 |
| `WORKING` | Normal operation | - |

## Logging

- **File**: `/mnt/ramdisk/iDom_log.log`
- **PID File**: `/mnt/ramdisk/pid-iDom.txt`
- **Levels**: INFO, DEBUG, CRITICAL

## Common Tasks

### Adding a New Command

1. Create `commandClass/command_<name>.h/.cpp` inheriting from `command`
2. Register in appropriate `commandhandler*.cpp`
3. Implement `execute()` method
4. Add tests in `BIT_TEST/` or `TEST/`

### Integrating a New Subsystem

1. Create interface in `src/<subsystem>/<subsystem>_interface.h`
2. Implement concrete class
3. Add to `thread_context`
4. Register thread in `iDom_server_OOP.cpp`
5. Update configuration schema

### Debugging

```bash
# View logs
tail -f /mnt/ramdisk/iDom_log.log

# Check process
ps aux | grep iDom_server-CMAKE

# Verify config
cat /etc/config/iDom_SERVER/iDom_serverConfig.json
```

## Important Notes

- RAM disk (`/mnt/ramdisk`) required for logs and state persistence
- Configuration must exist before running: `/etc/config/iDom_SERVER/`
- All subsystems controlled by flags in `runThread` section
- Thread pool defaults to 14 threads (configurable)
- Build uses C++20 features - requires modern compiler
