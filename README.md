# Arc Capture

A local photogrammetry desktop app built with C++20 and Qt Quick. Simulate a camera, import a photo set, align views with COLMAP and explore the resulting 3D geometry.

## Windows quick start

With Git for Windows installed, open PowerShell in a writable folder.

```powershell
git clone https://github.com/Mrunmoy/arc-capture.git
cd arc-capture
.\arc.cmd run
```

The first build downloads several hundred megabytes into the ignored `.tools` directory. Allow several GB for extraction and builds. The launcher provisions CMake, Ninja, Qt 6.8.3, MinGW 13.1 and COLMAP 4.2.1. It also fetches the CUDA build when NVIDIA hardware is detected. It does not install drivers or require administrator access. The launcher uses Git Bash. Keep the repository outside protected directories and use a short path on Windows.

The Windows x64 desktop is the first supported target. Other platforms need a local Qt 6.8 SDK with Quick, Quick Controls, Network, Concurrent and Test, C++20 compiler, Ninja, CMake and compatible COLMAP binaries. Use `./arc run` after setting `CMAKE_PREFIX_PATH`, `ARC_COLMAP` and optionally `ARC_GPU` to the appropriate SDK root and executable paths. These builds still need validation.

## Try a scan

1. Choose **Try the simulator**, select a scanner profile and click **Open preview**. Click the simulated vase to focus. Choose the frame count and press **Start scan**. Stop at any time. A frame already in flight can finish saving.
2. Use **Import folder** for real reconstruction. Select a single folder of overlapping JPEG or PNG photographs. Arc Capture copies originals into a new session. The simulated vase is a workflow fixture with very little matching detail.
3. Choose **Replay as camera** to simulate receiving those files one by one. Focus and start again. Stop partway to exercise partial scans. This creates another copy.
4. **Align photos** estimates camera poses and saves a sparse cloud. Three images is the minimum to try. Success depends on texture, overlap and camera coverage.
5. **Build mesh** runs the pipeline from scratch, including CUDA depth estimation, stereo fusion and Poisson reconstruction. CPU-only machines can perform sparse alignment. GPU matching can retry on CPU. Dense stereo currently requires a supported NVIDIA GPU and driver.
6. View **Points** or **Mesh**, drag to orbit and use the wheel to zoom. **Remove flat base** attempts to separate a single tabletop object into an additional mesh. Inspect the contact area and the underside. The original geometry is retained.
7. **Open folder** reveals the session. Reopen previous work from the session menu. Models are unscaled and require inspection before printing.

The desktop listens for [scanner announcements](Docs/scanner-discovery.md) on the local network. Choose a scanner to see its advertised camera, firmware and capabilities. Live capture and motor controls are simulated until the companion and ESP32 are integrated. The simulator focuses a UI reticle. It does not measure optical focus.

## Storage and automation

Sessions default to `%LOCALAPPDATA%\Arc Capture\scans` on Windows. Set `ARC_DATA` to choose another directory. Each session contains `images/` and timestamped `run-*/` folders with logs, intermediate models and available PLY exports. Object-only results use `object-*/`. The session browser prefers dense output over sparse output. Runs can consume multiple GB.

```powershell
.\arc.cmd build
.\arc.cmd check
.\arc.cmd format
.\arc.cmd run --trial "D:\photos\object"
.\arc.cmd run --trial "D:\photos\object" --dense
```

The trial commands import the specified folder into a new session and run the same reconstruction worker as the GUI. Inspect `progress.log` in the run directory on failure.

[Software layout](Software/README.md) · [Desktop design](Docs/architecture.md) · [Checks](Docs/quality.md) · [iOS handoff](Docs/ios/README.md) · [Milestone](Docs/milestone.md) · [Reconstruction results](Docs/validation.md)

## License

[MIT](LICENSE) covers original project code. Qt, COLMAP and other separately downloaded components retain their own licenses. Review those licenses before redistributing builds. See [COLMAP licensing](https://github.com/colmap/colmap/blob/main/doc/license.rst) and [Qt licensing](https://www.qt.io/licensing/).
