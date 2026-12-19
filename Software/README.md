# Software layout

Stable component paths. Create subdirectories as implementation proceeds. See [iOS ownership](../Docs/ios/README.md).

| Path | Responsibility |
| --- | --- |
| dashboard/ | Qt Quick desktop shell, custom controls, preview, gallery and job views |
| server/ | Desktop-hosted capture services and scan state machine |
| server/api/ | Device discovery, pairing, events and image transfer |
| server/devices/ | Phone and ESP32 adapters |
| server/capture/ | Scan plans, cancellation and recovery |
| server/database/ | SQLite catalogue and durable frame records |
| server/processing/ | Thumbnails, masks and quality checks |
| server/reconstruction/ | Engine adapters and alignment reports |
| server/workers/ | Isolated reconstruction processes |
| iphone/ | Swift camera companion |
| firmware/ | ESP32 motion and limit handling |
| simulator/ | Scripted phone, motion controller, clock and reconstruction worker |
| tests/ | CTest, Qt Test and Qt Quick Test suites |
| ../scripts/ | Local build and development helpers |

See the [architecture](../Docs/architecture.md) and [first test scenarios](../Docs/capture-protocol.md).
