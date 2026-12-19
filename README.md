# arc-capture

A desktop application for turning iPhone photos into 3D models with a motorised scanner. The first target is Windows, with a shared C++20 and Qt 6 interface planned for macOS and Linux.

**Status** — Design stage. There is no runnable application yet.

## Planned workflow

1. Launch Arc Capture and open the camera companion on the same local network.
2. Confirm the subject in the live view and check focus.
3. Start capture. Watch each photo arrive, or stop at any time.
4. Review the saved photos, check alignment and decide whether to build a mesh.

The first development milestone is a simulated scan that can be stopped, reopened and assessed without a phone, motors or GPU.

[Software layout](Software/README.md) | [Architecture](Docs/architecture.md) | [Acceptance tests](Docs/capture-protocol.md)

## License

[MIT](LICENSE) covers this project's original code. Third-party components retain their own licenses.
