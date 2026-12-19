# Desktop architecture proposal

Launch one Qt 6 application. The desktop owns the v1 scan plan and is the sole sender of motion commands. The phone controls exposure and focus. The ESP32 enforces local motion limits and communication loss handling. A future phone coordinator can use the same protocol.

## Interaction

Start on the scanner connection screen. Browse continuously using the [scanner discovery contract](scanner-discovery.md). Support explicit pairing and a manual connection fallback. Distinguish discovery, trust, permissions and readiness. Keep a paired camera selected if another appears.

Display a low-latency preview. Begin with a centre guide and click-to-focus. Map through letterboxing, crop, rotation and mirroring before sending a normalised point to the phone. Wait for the camera response. Later, suggest a foreground outline using the calibrated base and an empty reference image. Let the operator correct it. Recheck focus after tilt changes during validation.

Show saved frames against planned frames and append thumbnails as they arrive. Keep Stop accessible. Open the same gallery after completion, cancellation or interruption.

## Boundaries

Use C++20 with CMake. Keep the state machine independent of Qt and wall time. Inject the clock, camera, motion, storage and reconstruction interfaces through constructors at startup. Use Qt signals and slots at the adapter and presentation boundaries. Expose view models and a QAbstractListModel to QML. Customise Qt Quick Controls while preserving keyboard and accessibility behaviour.

Keep networking asynchronous. Use separate bounded paths for preview, commands and originals. Replace stale preview frames and throttle capture when storage falls behind. Offload image decoding and file writes. Only update UI models on the GUI thread. Run reconstruction via asynchronous QProcess with progress events, cancellation and crash reporting. Never wait synchronously in a UI handler.

Store originals, metadata and derived outputs outside Git, grouped by scan ID. Keep each reconstruction run separate. Allow folder import. Start with COLMAP and verify GPU support against the installed build. Report unavailable backends explicitly on each OS.

## Can these photos produce a model?

Check readable, distinct frames and show blur and coverage warnings. Offer a sparse alignment trial before dense processing. Inspect the largest connected group, registered views and their distribution around the subject. Mask the stationary background for turntable scans. Show evidence and suggested missing views. A successful alignment cannot guarantee a complete mesh or accurate dimensions. Preserve the dataset even if alignment fails.
