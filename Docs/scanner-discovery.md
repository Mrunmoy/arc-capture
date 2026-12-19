# Scanner discovery v1

The desktop browses `_arc-scanner._tcp.local.` over IPv4 multicast DNS on the local network. The desktop starts listening when the GUI opens and continues during capture and review. The command-line reconstruction trial does not start discovery.

## Publishing from a companion

Advertise one DNS-SD service per scanner using the service type `_arc-scanner._tcp` in the local domain. Use a human-readable instance name such as `Studio`. Advertise the companion's actual TCP port and host via SRV. Publish a TXT record with separate UTF-8 strings like these.

| Key | Example | Meaning |
| --- | --- | --- |
| v | 1 | Required discovery schema version |
| id | 821a2558-6263-4137-9c48-9563becd9177 | Required stable, opaque scanner ID across reconnects |
| camera | iPhone 15 Pro | Attached camera model |
| fw | 1.4.0 | Scanner firmware version |
| caps | preview,focus,capture,mesh | Comma-separated capabilities. Only advertise implemented features |

Use an app-generated ID. Keep credentials and personal information out of the records. Update TXT when the attached camera or capabilities change. Withdraw the service on shutdown. The desktop needs matching PTR, SRV and TXT records and tracks each record's expiry independently, with a local maximum of 120 seconds. A zero TTL withdraws the record immediately. The desktop keeps the selected ID through reordering and temporary loss.

Advertisements are unverified. Selecting a network device shows its details only. No connection, motion command, media transfer or pairing takes place. The discovery format is a desktop proposal for the companion team. The capture protocol remains separate.

## Testing without hardware

Open **Try the simulator**, choose **Studio**, **Workbench** or **Mini**, then **Open preview**. These are local sample profiles with fictional firmware and capabilities. All use the same virtual camera. The mesh label demonstrates future capability reporting. Actual reconstruction uses the desktop.

The normal build tests DNS packet handling and the Qt workflow without a network. To additionally exercise a real IPv4 multicast socket on a host with a multicast-capable adapter, run the following in PowerShell.

```powershell
$env:ARC_TEST_MDNS = "1"
.\arc.cmd build
Remove-Item Env:ARC_TEST_MDNS
```

The opt-in publisher uses a local multicast hop limit of zero. The test checks both arrival and withdrawal. It does not validate communication between separate devices. If no device appears, verify that both devices share a local network and that the network permits multicast between clients on UDP 5353.
