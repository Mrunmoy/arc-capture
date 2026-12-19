# iOS coordination

Develop the camera companion on `codex/ios-camera` from current main. The iOS agent owns `Software/iphone/`, `Docs/ios/` and `.github/workflows/ios.yml`. Keep iOS build outputs, signing assets and personal settings out of Git.

Draft the v1 messages, transfer and pairing rules in `Docs/ios/protocol-proposal.md` with sample JSON in `Docs/ios/fixtures/`. The desktop controls motion and sequencing. The phone advertises, previews, focuses, captures and retains unacknowledged originals. Test against a mock desktop. The wire contract is pending joint review. The [acceptance scenarios](../capture-protocol.md) describe behaviour, not a final schema.

The desktop agent maintains the root build, scripts, shared docs and desktop code. Coordinate changes outside these paths before editing shared files.
