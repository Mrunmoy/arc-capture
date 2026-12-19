# First acceptance tests

Run with a virtual clock and injected devices. Repeat through the desktop UI with loopback adapters and generated fixtures. No physical devices or GPU are required.

1. Launch with no devices. Announce a phone after launch. Pair once, reconnect and show a preview without restarting. Ignore duplicate announcements.
2. Click the subject on a rotated, letterboxed preview. Verify the phone receives the correct point. Reject clicks outside the image. Prevent capture until focus and motion readiness are confirmed.
3. Start a 12-frame plan. For each pose, await a matching settled event before capture. Store the original atomically, commit metadata and acknowledge receipt. Advance once per unique saved frame. Replay duplicate and stale events.
4. Stop after five saves while frame six uploads. Cancel future work immediately, request motion stop and show stopping until confirmed. If contact is lost, show unknown motion state and require position verification before resuming. Accept a valid outstanding upload once. Never command pose seven. Reopen the gallery after restart and verify all committed frames.
5. Simulate a full disk, lost acknowledgement and worker crash. Preserve originals, report the affected stage and allow safe retries. Reconcile interrupted writes on restart.
6. Run failed and successful alignment trials on the partial gallery. Verify that dense reconstruction starts only on request. Keep the gallery interactive while the worker runs.

Every command carries a scan ID and unique command ID. Correlate pose and frame events by ID. Use a new attempt ID for a requested retake. A transfer retry reuses its original ID. Never replay an uncertain relative move on timeout.
