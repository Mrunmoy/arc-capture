import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs
import Arc 1.0

ApplicationWindow {
    id: root
    width: 1320
    height: 840
    minimumWidth: 1000
    minimumHeight: 680
    visible: true
    title: "Arc Capture"
    color: "#080e1c"
    font.family: Qt.platform.os === "windows" ? "Segoe UI" : "Sans Serif"
    font.pixelSize: 14

    readonly property color accent: "#66c5ff"
    readonly property color primaryBlue: "#115de0"
    readonly property color raised: "#20314c"
    palette.highlight: primaryBlue
    palette.highlightedText: "#ffffff"
    readonly property color textColor: "#f7faff"
    readonly property color muted: "#a9bad4"
    readonly property color panel: "#111d32"
    readonly property color line: "#293c59"
    readonly property bool compact: height < 800
    readonly property int pad: compact ? 14 : 20
    readonly property string phase: studio.state
    readonly property bool discovering: phase === "Discovering"
    readonly property var devices: studio.discovery.devices
    readonly property int networkCount: devices.filter(d => !d.demo).length
    property string deviceId: ""
    readonly property var device: devices.find(d => d.id === deviceId) || null
    function capabilityTitle(key) {
        switch (key) {
        case "preview": return "Preview"
        case "focus": return "Focus"
        case "capture": return "Photos"
        case "mesh": return "On-device mesh"
        default: return key
        }
    }
    readonly property bool live: ["Preview", "Ready"].includes(phase)
    readonly property bool scanning: ["Moving", "Uploading", "Stopping"].includes(phase)
    readonly property bool job: phase === "Importing" || phase === "Aligning"
    readonly property bool busy: scanning || job
    readonly property bool reviewing: ["Reviewing", "Complete", "Stopped"].includes(phase)
    readonly property bool hasCloud: studio.cloud.toString().length > 0
    readonly property bool canBuild: reviewing && studio.saved >= 3
    readonly property color statusColor: phase === "Stopped" || (reviewing && !canBuild) ? "#f5bb77" : accent
    property bool modelView: false
    property bool meshView: false
    property bool objectView: false
    readonly property bool hasObject: studio.objectMesh.toString().length > 0
    onHasObjectChanged: if (!hasObject) objectView = false
    readonly property bool hasMesh: studio.mesh.toString().length > 0
    onHasMeshChanged: if (!hasMesh) meshView = false
    property int selected: -1
    property real fx: 0.5
    property real fy: 0.5
    property int planned: 12
    property string activeSession: studio.session
    readonly property int current: selected >= 0 && selected < studio.saved ? selected : studio.saved - 1
    readonly property bool showingFrame: current >= 0 && (selected >= 0 || reviewing || job)
    readonly property url picture: showingFrame && current < studio.frames.length ? studio.frames[current] :
        (live || scanning ? studio.preview : "")

    onActiveSessionChanged: {
        selected = -1
        modelView = false
        if (strip) Qt.callLater(strip.revealCurrent)
    }
    onHasCloudChanged: if (!hasCloud) modelView = false
    onPhaseChanged: {
        if (phase === "Preview" || phase === "Searching") {
            modelView = false
            selected = -1
        }
        if (phase === "Aligning") modelView = false
    }

    component LabelText: Text {
        color: root.textColor
        font.family: root.font.family
        font.pixelSize: 14
        verticalAlignment: Text.AlignVCenter
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component Hint: LabelText {
        color: root.muted
        font.pixelSize: 12
    }
    component Kicker: Hint {
        font.pixelSize: 11
        font.weight: Font.DemiBold
        font.letterSpacing: 1.4
    }
    component Surface: Rectangle {
        color: root.panel
        radius: 13
        border.color: root.line
    }
    component Glyph: Canvas {
        property string symbol
        property color ink: root.textColor
        implicitWidth: 20
        implicitHeight: 20
        onInkChanged: requestPaint()
        onSymbolChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.reset()
            c.scale(width / 24, height / 24)
            c.strokeStyle = ink
            c.fillStyle = ink
            c.lineWidth = 1.8
            c.lineCap = "round"
            c.lineJoin = "round"
            function stroke(p) {
                c.beginPath()
                c.moveTo(p[0],p[1])
                for (let i=2;i<p.length;i+=2) c.lineTo(p[i],p[i+1])
                c.stroke()
            }
            if (symbol === "folder") {
                stroke([2,19,2,5,9,5,12,8,22,8,22,19,2,19,2,10,22,10])
            } else if (symbol === "import") {
                stroke([3,15,3,20,21,20,21,15])
                stroke([12,3,12,15])
                stroke([7,10,12,15,17,10])
            } else if (symbol === "plus") {
                stroke([12,5,12,19])
                stroke([5,12,19,12])
            } else if (symbol === "minus") {
                stroke([5,12,19,12])
            } else if (symbol === "chevron") {
                stroke([6,10,12,16,18,10])
            } else if (symbol === "cube") {
                stroke([12,2,21,7,21,17,12,22,3,17,3,7,12,2])
                stroke([3,7,12,12,21,7])
                stroke([12,12,12,22])
            } else if (symbol === "play") {
                stroke([6,4,19,12,6,20,6,4])
                c.fill()
            } else if (symbol === "stop") {
                c.fillRect(5,5,14,14)
            } else if (symbol === "focus") {
                stroke([3,8,3,3,8,3])
                stroke([16,3,21,3,21,8])
                stroke([21,16,21,21,16,21])
                stroke([8,21,3,21,3,16])
                c.beginPath()
                c.arc(12,12,4,0,2*Math.PI)
                c.stroke()
            }
        }
    }
    component ActionButton: Button {
        id: button
        property string symbol: ""
        property bool primary: false
        property bool danger: false
        property bool quiet: false
        property color tone: primary ? "#ffffff" : danger ? "#28100d" : root.textColor
        hoverEnabled: true
        implicitHeight: 37
        implicitWidth: labelRow.implicitWidth + (text.length > 0 ? 28 : 14)
        opacity: enabled ? 1 : 0.42
        background: Rectangle {
            radius: 8
            color: {
                const base = button.danger ? "#ff9487" : button.primary ? root.primaryBlue :
                    button.quiet && !button.hovered ? "transparent" : root.raised
                return button.down ? Qt.darker(base,1.17) : button.hovered ? Qt.lighter(base,1.13) : base
            }
            border.width: button.visualFocus || !(button.quiet || button.primary || button.danger) ? 1 : 0
            border.color: button.visualFocus ? "#ffffff" : "#405778"
        }
        contentItem: Item {
            Row {
                id: labelRow
                anchors.centerIn: parent
                spacing: 7
                Glyph {
                    width: 18
                    height: 18
                    anchors.verticalCenter: parent.verticalCenter
                    visible: button.symbol.length > 0
                    symbol: button.symbol
                    ink: button.tone
                }
                LabelText {
                    visible: button.text.length > 0
                    anchors.verticalCenter: parent.verticalCenter
                    text: button.text
                    font.weight: Font.DemiBold
                    font.pixelSize: 13
                    color: button.tone
                }
            }
        }
    }

    FolderDialog {
        id: picker
        title: "Select a folder of photographs"
        onAccepted: studio.importFolder(selectedFolder)
    }
    Shortcut {
        sequence: "Escape"
        enabled: root.busy && !studio.cancelling
        onActivated: root.scanning ? studio.stop() : studio.cancelJob()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.pad
        spacing: root.compact ? 10 : 16
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Image {
                objectName: "brandIcon"
                source: "arc-capture.png"
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                sourceSize: Qt.size(40, 40)
                fillMode: Image.PreserveAspectFit
            }
            LabelText { text: "Arc Capture"; font.pixelSize: 21; font.weight: Font.DemiBold }
            Rectangle { Layout.leftMargin: 10; Layout.rightMargin: 10; implicitHeight: 25; implicitWidth: 1; color: root.line }
            ComboBox {
                id: browser
                Layout.preferredWidth: Math.min(330,root.width * 0.28)
                implicitHeight: 38
                enabled: !root.busy && count > 0
                model: studio.sessions
                Binding on currentIndex {
                    value: studio.sessions.indexOf(studio.session)
                    delayed: true
                }
                displayText: studio.session || (count > 0 ? "Open saved session" : "No saved sessions")
                Accessible.name: "Saved sessions"
                onActivated: index => studio.openSession(textAt(index))
                palette.window: root.panel
                palette.base: root.panel
                palette.text: root.textColor
                palette.buttonText: root.textColor
                palette.highlight: "#173961"
                palette.highlightedText: root.accent
                background: Rectangle {
                    radius: 7
                    color: browser.hovered ? root.raised : root.panel
                    border.color: browser.visualFocus ? root.accent : root.line
                }
                indicator: Glyph {
                    x: browser.width - 28
                    y: (browser.height-height)/2
                    symbol: "chevron"
                    ink: root.muted
                }
                contentItem: LabelText {
                    text: browser.displayText
                    font.pixelSize: 13
                    color: browser.enabled ? root.textColor : root.muted
                    leftPadding: 9
                    rightPadding: 30
                }
            }
            Item { Layout.fillWidth: true }
            ActionButton {
                visible: !root.discovering
                text: root.networkCount ? "Scanners (" + root.networkCount + ")" : "Scanners"
                symbol: "focus"
                quiet: true
                enabled: !root.busy
                onClicked: studio.browse()
            }
            ActionButton { visible: !root.discovering; text: "Import folder"; symbol: "import"; enabled: !root.busy; onClicked: picker.open() }
        }

        RowLayout {
            visible: root.discovering
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.pad
            Surface {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#00000e"
                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width - 52
                    spacing: root.compact ? 12 : 18
                    Item {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: root.compact ? 236 : 300
                        Layout.preferredHeight: Layout.preferredWidth
                        Repeater {
                            model: [1, 0.84]
                            Rectangle {
                                anchors.centerIn: parent
                                width: parent.width * modelData
                                height: width
                                radius: width / 2
                                color: "transparent"
                                border.color: modelData === 1 ? "#101f3b" : "#183258"
                            }
                        }
                        Image {
                            anchors.centerIn: parent
                            width: parent.width * 0.58
                            height: width
                            source: "arc-capture.png"
                            fillMode: Image.PreserveAspectFit
                            sourceSize: Qt.size(width, height)
                        }
                        Repeater {
                            model: [0,1,2]
                            Rectangle {
                                visible: !root.device
                                width: 8
                                height: 8
                                radius: 4
                                color: root.accent
                                x: parent.width * [0.5, 0.09, 0.91][index] - 4
                                y: parent.height * [0, 0.5, 0.5][index] - 4
                                SequentialAnimation on opacity {
                                    running: root.discovering && !root.device
                                    loops: Animation.Infinite
                                    PauseAnimation { duration: index * 240 }
                                    NumberAnimation { to: 0.25; duration: 800 }
                                    NumberAnimation { to: 1; duration: 800 }
                                    PauseAnimation { duration: (2-index) * 240 }
                                }
                            }
                        }
                    }
                    LabelText {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: root.device ? root.device.name : root.devices.length ? "Choose a scanner" : "Looking for scanners"
                        font.pixelSize: root.compact ? 26 : 31
                        font.weight: Font.DemiBold
                    }
                    Hint {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        font.pixelSize: 15
                        text: root.device ? (root.device.demo ? "Simulated camera  ·  " : "Advertised camera  ·  ") + (root.device.camera || "Unknown") :
                            root.devices.length ? "Select a device to see its camera and capabilities." :
                            "Open Arc Capture on your phone.\nKeep both devices on the same local network."
                    }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 28
                    spacing: 12
                    Repeater {
                        model: ["01   Connect", "02   Focus", "03   Scan", "04   Review"]
                        Row {
                            spacing: 12
                            LabelText { text: modelData; color: index === 0 ? root.accent : root.muted; font.pixelSize: 13 }
                            Rectangle { visible: index < 3; width: 16; height: 1; color: root.line; anchors.verticalCenter: parent.verticalCenter }
                        }
                    }
                }
            }
            Surface {
                Layout.preferredWidth: Math.min(438, root.width * 0.39)
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: root.compact ? 22 : 30
                    spacing: root.compact ? 13 : 18
                    RowLayout {
                        Layout.fillWidth: true
                        Kicker { text: "DEVICE CONNECTION" }
                        Item { Layout.fillWidth: true }
                        Rectangle { implicitWidth: 7; implicitHeight: 7; radius: 4; color: studio.discovery.issue ? "#f5bb77" : root.accent }
                        Hint { text: studio.discovery.issue ? "Offline" : root.networkCount ? root.networkCount + " found" : "Searching LAN"; color: root.accent }
                    }
                    LabelText { text: "Scanner"; font.pixelSize: 26; font.weight: Font.DemiBold }
                    ComboBox {
                        id: scanners
                        objectName: "scannerPicker"
                        Accessible.name: "Available scanners"
                        Layout.fillWidth: true
                        implicitHeight: 48
                        model: root.devices
                        textRole: "name"
                        valueRole: "id"
                        enabled: count > 0
                        Binding on currentIndex {
                            value: root.devices.findIndex(d => d.id === root.deviceId)
                            delayed: true
                        }
                        onActivated: index => root.deviceId = valueAt(index)
                        palette.window: root.panel
                        palette.base: root.panel
                        palette.button: root.panel
                        palette.text: root.textColor
                        palette.buttonText: root.textColor
                        background: Rectangle {
                            radius: 8
                            color: "#0a1426"
                            border.color: scanners.activeFocus || scanners.hovered ? root.accent : "#405778"
                        }
                        contentItem: LabelText {
                            leftPadding: 14
                            rightPadding: 36
                            text: root.device ? root.device.name + (root.device.demo ? "  ·  Simulator" : "") :
                                scanners.count ? "Select a scanner" : "No scanners found yet"
                            color: scanners.enabled ? root.textColor : root.muted
                        }
                        indicator: Glyph {
                            x: scanners.width - 30
                            y: (scanners.height-height)/2
                            symbol: "chevron"
                            ink: root.muted
                        }
                        delegate: ItemDelegate {
                            width: scanners.width
                            height: 54
                            highlighted: scanners.highlightedIndex === index
                            background: Rectangle { color: parent.highlighted ? root.raised : root.panel }
                            contentItem: Column {
                                spacing: 3
                                LabelText { width: parent.width; text: modelData.name + (modelData.demo ? "  ·  Simulator" : "") }
                                Hint { width: parent.width; text: modelData.camera || "Camera unknown" }
                            }
                        }
                    }
                    Hint {
                        visible: !root.device || !!studio.discovery.issue
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        font.pixelSize: 14
                        text: studio.discovery.issue || (root.deviceId ? "Scanner went offline. Waiting for it to return." :
                            root.devices.length ? "Choose a scanner above to inspect its details." : "Scanners appear here automatically when they come online.")
                    }
                    ColumnLayout {
                        visible: !!root.device
                        Layout.fillWidth: true
                        spacing: 12
                        Repeater {
                            model: root.device ? [
                                ["Camera", root.device.camera || "Unknown"],
                                ["Firmware", root.device.firmware || "Unknown"],
                                ["Source", root.device.demo ? "Simulator" : "Local network"]
                            ] : []
                            RowLayout {
                                Layout.fillWidth: true
                                Hint { text: modelData[0]; Layout.preferredWidth: 78; font.pixelSize: 13 }
                                LabelText { Layout.fillWidth: true; text: modelData[1]; horizontalAlignment: Text.AlignRight }
                            }
                        }
                        Hint {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            text: root.device && root.device.capabilities.length ? root.device.capabilities.map(c => root.capabilityTitle(c)).join("  ·  ") : "No capabilities reported"
                            color: root.accent
                            font.pixelSize: 13
                        }
                        Hint {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: root.device && root.device.demo ? "Sample device profile. Capture uses a virtual camera. Mesh processing runs on this computer." :
                                "Discovered only. Pairing and live controls are not available yet."
                        }
                        ActionButton {
                            objectName: "openPreview"
                            visible: !!root.device && root.device.demo
                            Layout.fillWidth: true
                            primary: true
                            implicitHeight: 44
                            symbol: "play"
                            text: "Open preview"
                            onClicked: if (root.device && root.device.demo) studio.simulate()
                        }
                    }
                    Item { Layout.fillHeight: true }
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: root.line }
                    Kicker { text: "WITHOUT A SCANNER" }
                    ActionButton {
                        objectName: "trySimulator"
                        Layout.fillWidth: true
                        primary: !root.devices.length
                        implicitHeight: 43
                        symbol: "cube"
                        text: studio.discovery.demos ? "Hide simulators" : "Try the simulator"
                        onClicked: {
                            const showing = studio.discovery.demos
                            if (showing && root.device && root.device.demo) root.deviceId = ""
                            studio.discovery.setDemos(!showing)
                            if (!showing) root.deviceId = root.devices.find(d => d.demo).id
                        }
                    }
                    ActionButton {
                        Layout.fillWidth: true
                        implicitHeight: 42
                        text: "Import photo folder"
                        symbol: "import"
                        onClicked: picker.open()
                    }
                }
            }
        }
        RowLayout {
            visible: !root.discovering
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.compact ? 10 : 16
            Surface {
                Layout.fillWidth: true
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        ActionButton {
                            text: root.reviewing || root.job ? "Photos" : "Camera"
                            quiet: root.modelView
                            tone: root.modelView ? root.muted : root.textColor
                            implicitHeight: 32
                            onClicked: root.modelView = false
                        }
                        ActionButton {
                            text: root.hasMesh ? "Points" : "3D model"
                            symbol: "cube"
                            quiet: !root.modelView || root.meshView
                            enabled: root.hasCloud
                            tone: root.modelView && !root.meshView ? root.accent : root.muted
                            implicitHeight: 32
                            onClicked: { root.objectView = false; root.meshView = false; root.modelView = true }
                        }
                        ActionButton {
                            text: "Mesh"
                            visible: root.hasMesh
                            quiet: root.objectView || !root.meshView || !root.modelView
                            tone: quiet ? root.muted : root.accent
                            implicitHeight: 32
                            onClicked: { root.objectView = false; root.meshView = true; root.modelView = true }
                        }
                        ActionButton {
                            text: "Object"
                            visible: root.hasObject
                            quiet: !root.objectView || !root.modelView
                            tone: quiet ? root.muted : root.accent
                            implicitHeight: 32
                            onClicked: { root.objectView = true; root.meshView = true; root.modelView = true }
                        }
                        Item { Layout.fillWidth: true }
                        Kicker {
                            Layout.rightMargin: 7
                            text: root.modelView ? "3D VIEW" : root.showingFrame ? "FRAME  " + (root.current + 1) + "  /  " + studio.saved : root.reviewing || root.job ? "NO PHOTOS" : "SIMULATOR"
                            color: root.modelView || !root.showingFrame ? root.accent : root.muted
                        }
                    }
                    Rectangle {
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        radius: 8
                        color: "#050a15"
                        clip: true
                        Image {
                            id: preview
                            objectName: "cameraPreview"
                            anchors.fill: parent
                            visible: !root.modelView
                            asynchronous: true
                            retainWhileLoading: root.scanning
                            autoTransform: true
                            sourceSize.width: 1920
                            source: root.picture
                            fillMode: Image.PreserveAspectFit
                            MouseArea {
                                anchors.centerIn: parent
                                width: preview.paintedWidth
                                height: preview.paintedHeight
                                enabled: root.live && preview.status === Image.Ready
                                cursorShape: Qt.CrossCursor
                                onClicked: event => {
                                    root.fx = event.x / width
                                    root.fy = event.y / height
                                    studio.focus(root.fx,root.fy)
                                }
                                Glyph {
                                    visible: root.phase === "Ready" || (root.scanning && !root.showingFrame)
                                    width: 46
                                    height: 46
                                    x: root.fx * parent.width - width / 2
                                    y: root.fy * parent.height - height / 2
                                    ink: root.accent
                                    symbol: "focus"
                                }
                            }
                        }
                        LabelText {
                            anchors.centerIn: parent
                            visible: !root.modelView && (preview.status === Image.Null || preview.status === Image.Error)
                            color: root.muted
                            text: preview.status === Image.Error ? "Preview unavailable" : root.phase === "Searching" ? "Looking for the simulated camera…" : root.phase === "Stopped" ? "Stopped before the first photo" : "No photos yet"
                        }
                        Rectangle {
                            visible: root.phase === "Preview" && preview.status === Image.Ready
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 20
                            width: 176; height: 32; radius: 16; color: "#df080e1c"
                            LabelText { anchors.centerIn: parent; text: "Click object to focus"; color: root.accent }
                        }
                        Loader {
                            id: viewport
                            anchors.fill: parent
                            active: root.hasCloud
                            visible: root.modelView
                            sourceComponent: CloudView { source: root.objectView && root.hasObject ? studio.objectMesh : root.meshView && root.hasMesh ? studio.mesh : studio.cloud }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 6
                        Layout.rightMargin: 6
                        Layout.preferredHeight: 23
                        Hint {
                            Layout.fillWidth: true
                            text: root.modelView && viewport.item ? viewport.item.status :
                                root.live ? (root.phase === "Ready" ? "Focus set. Click again to adjust." : studio.replayCount ? "Replaying saved originals" : (root.device && root.device.demo ? root.device.camera + "  ·  " : "") + "Simulator  ·  960 × 600") :
                                root.showingFrame ? decodeURIComponent(root.picture.toString().split("/").pop()) :
                                root.scanning ? "Simulated camera feed" : root.reviewing ? "No saved photos" : "Waiting for a photo"
                        }
                        ActionButton {
                            visible: root.modelView || (root.scanning && root.selected >= 0)
                            text: root.modelView ? "Reset view" : "Return to live"
                            implicitHeight: 24
                            quiet: true
                            onClicked: {
                                if (root.modelView && viewport.item) viewport.item.reset()
                                else root.selected = -1
                            }
                        }
                    }
                }
            }

            Surface {
                Layout.preferredWidth: Math.min(346, root.width * 0.30)
                Layout.fillHeight: true
                Flickable {
                    id: inspector
                    anchors.fill: parent
                    anchors.margins: root.pad
                    clip: true
                    contentWidth: width
                    contentHeight: Math.max(height, root.compact ? 435 : 510)
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar {}
                    ColumnLayout {
                        id: controls
                        width: inspector.width
                        height: inspector.contentHeight
                        spacing: root.compact ? 8 : 12
                        RowLayout {
                            Layout.fillWidth: true
                            Kicker { text: root.reviewing || root.job ? "SESSION" : "CAPTURE" }
                            Item { Layout.fillWidth: true }
                            Rectangle { implicitWidth: 7; implicitHeight: 7; radius: 4; color: root.statusColor }
                            LabelText { text: studio.cancelling ? "Cancelling…" : root.phase; color: root.statusColor; font.pixelSize: 13 }
                        }
                        LabelText {
                            Layout.fillWidth: true
                            text: root.phase === "Importing" ? "Importing photos" :
                                root.phase === "Aligning" ? "Reconstruction" :
                                root.modelView ? "3D review" : root.reviewing ? "Photo review" : studio.replayCount ? "Photo replay" : root.device && root.device.demo ? root.device.name + "  ·  Simulator" : "Camera simulator"
                            font.weight: Font.DemiBold
                            font.pixelSize: root.compact ? 21 : 24
                        }
                        Hint {
                            Layout.fillWidth: true
                            text: studio.message || ({
                                "Searching": "Waiting for the simulated camera…",
                                "Preview": "Click the object in the preview to focus, then start your scan.",
                                "Ready": studio.replayCount ? "Focus set. Replay " + studio.replayCount + " photos into a new session." : "Focus set. Choose how many views to capture in a full rotation.",
                                "Moving": "Moving to the next simulated viewpoint…",
                                "Uploading": "Saving a simulated frame…",
                                "Stopping": "Finishing the current frame…",
                                "Stopped": studio.saved ? "Scan stopped. All saved photos are available for review." : "No photos were saved. Choose a scanner to try again.",
                                "Complete": "Capture complete. Select a photo below to inspect it.",
                                "Reviewing": studio.saved ? "Select a photo below to inspect it." : "This session has no saved photos."
                            })[root.phase] || ""
                            wrapMode: Text.Wrap
                            maximumLineCount: root.compact ? 3 : 4
                            font.pixelSize: 13
                            ToolTip.visible: hoveredMessage.hovered && truncated
                            ToolTip.text: text
                            HoverHandler { id: hoveredMessage }
                        }
                        RowLayout {
                            visible: !studio.replayCount && !root.reviewing && !root.job && !root.scanning
                            Layout.fillWidth: true
                            LabelText { text: "Frames"; Layout.fillWidth: true }
                            ActionButton { symbol: "minus"; Accessible.name: "Decrease frame count"; enabled: root.planned > 6; onClicked: root.planned -= 6 }
                            LabelText { text: root.planned; horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 38; font.weight: Font.DemiBold }
                            ActionButton { symbol: "plus"; Accessible.name: "Increase frame count"; enabled: root.planned < 120; onClicked: root.planned += 6 }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: root.scanning || root.reviewing || root.job
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                LabelText { text: "Saved photos"; Layout.fillWidth: true }
                                LabelText { text: studio.saved + (root.phase === "Importing" || studio.total > studio.saved ? " / " + studio.total : ""); font.weight: Font.DemiBold }
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 6
                                radius: 3
                                id: progress
                                visible: root.busy
                                color: "#304766"
                                property bool indeterminate: root.phase === "Aligning"
                                Rectangle {
                                    visible: parent.indeterminate
                                    height: parent.height
                                    radius: 3
                                    color: root.accent
                                    width: parent.width * 0.28
                                    SequentialAnimation on x {
                                        running: root.phase === "Aligning"
                                        loops: Animation.Infinite
                                        NumberAnimation { from: 0; to: progress.width * 0.72; duration: 900; easing.type: Easing.InOutSine }
                                        NumberAnimation { from: progress.width * 0.72; to: 0; duration: 900; easing.type: Easing.InOutSine }
                                    }
                                }
                                Rectangle {
                                    visible: !parent.indeterminate
                                    height: parent.height
                                    radius: 3
                                    width: parent.width * Math.min(1,studio.saved / Math.max(1,studio.total))
                                    color: root.accent
                                    Behavior on width { NumberAnimation { duration: 140 } }
                                }
                            }
                        }
                        ActionButton {
                            visible: !root.reviewing
                            Layout.fillWidth: true
                            implicitHeight: root.compact ? 39 : 46
                            objectName: "captureButton"
                            danger: root.busy
                            primary: !danger && enabled
                            opacity: enabled ? 1 : 0.7
                            enabled: root.phase === "Ready" || (root.busy && !studio.cancelling && root.phase !== "Stopping")
                            symbol: danger ? "stop" : "play"
                            text: root.phase === "Preview" ? "Focus preview to start" : studio.cancelling ? "Cancelling…" : root.job ? "Cancel job" : root.phase === "Stopping" ? "Stopping…" : root.scanning ? "Stop scan" : "Start scan"
                            onClicked: {
                                if (root.scanning) studio.stop()
                                else if (root.job) studio.cancelJob()
                                else studio.start(root.planned)
                            }
                        }
                        Hint {
                            visible: root.reviewing
                            Layout.fillWidth: true
                            text: root.hasObject ? "Object mesh available" : root.hasMesh ? "Surface mesh available" : root.hasCloud ? "Point cloud available" : root.canBuild ? "Enough photos to try alignment" : studio.saved === 2 ? "1 more overlapping photo needed" : (3 - studio.saved) + " more overlapping photos needed"
                            color: root.statusColor
                        }
                        ActionButton {
                            visible: root.reviewing && !root.canBuild
                            text: "Choose scanner"
                            primary: true
                            Layout.fillWidth: true
                            onClicked: studio.browse()
                        }
                        Item { Layout.fillHeight: true }
                        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: root.line }
                        ColumnLayout {
                            visible: !root.reviewing && !root.job
                            Layout.fillWidth: true
                            spacing: root.compact ? 7 : 12
                            Kicker { text: "SCAN GUIDE" }
                            Repeater {
                                model: ["Connect scanner", "Focus on the object", "Capture photos", "Review and build"]
                                RowLayout {
                                    Layout.fillWidth: true
                                    readonly property int currentStep: root.scanning || root.phase === "Ready" ? 2 : root.phase === "Searching" ? 0 : 1
                                    Rectangle {
                                        implicitWidth: 22; implicitHeight: 22; radius: 11
                                        color: index === parent.currentStep ? root.primaryBlue : root.raised
                                        LabelText {
                                            anchors.centerIn: parent
                                            text: index < parent.parent.currentStep ? "✓" : index + 1
                                            color: index < parent.parent.currentStep ? root.accent : root.textColor
                                            font.pixelSize: 12
                                        }
                                    }
                                    LabelText {
                                        Layout.fillWidth: true
                                        text: modelData
                                        color: index === parent.currentStep ? root.textColor : root.muted
                                        font.pixelSize: 13
                                    }
                                }
                            }
                        }
                        Kicker { visible: root.reviewing || root.job; text: "RECONSTRUCTION" }
                        Hint {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            visible: root.reviewing || root.job
                            text: !studio.alignmentAvailable && !studio.denseAvailable ? "Install COLMAP to enable reconstruction." :
                                root.job ? "You can keep browsing photos while this job runs." :
                                !root.canBuild ? "Use at least 3 overlapping photos for alignment." :
                                !studio.alignmentAvailable ? "Only the dense reconstruction backend is available." :
                                studio.denseAvailable ? "Align photos for a point cloud or build a surface mesh." :
                                "Sparse alignment available. Dense processing is unavailable."
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            symbol: "focus"
                            visible: root.reviewing || root.job
                            text: "Align photos"
                            primary: enabled && !root.hasCloud
                            enabled: root.canBuild && studio.alignmentAvailable
                            onClicked: studio.align(false)
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            symbol: "cube"
                            visible: root.reviewing || root.job
                            text: "Build mesh"
                            primary: enabled && root.hasCloud
                            enabled: root.canBuild && studio.denseAvailable
                            onClicked: studio.align(true)
                        }
                        ActionButton {
                            visible: root.reviewing && studio.cloud.toString().endsWith("/dense.ply")
                            enabled: studio.alignmentAvailable
                            Layout.fillWidth: true
                            text: "Remove flat base"
                            ToolTip.visible: hovered
                            ToolTip.text: "Save an experimental object-only mesh. Original files stay available."
                            onClicked: studio.isolate()
                        }
                    }
                }
            }
        }

        Surface {
            visible: !root.discovering
            Layout.fillWidth: true
            Layout.preferredHeight: root.compact ? 123 : 163
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: root.compact ? 10 : 14
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    LabelText { text: "Photos"; font.weight: Font.DemiBold; font.pixelSize: 16 }
                    Hint { text: studio.saved; Layout.leftMargin: 4 }
                    Item { Layout.fillWidth: true }
                    ActionButton {
                        visible: root.reviewing && studio.saved > 0
                        text: "Replay as camera"
                        quiet: true
                        implicitHeight: 27
                        onClicked: studio.replay()
                    }
                    Hint { text: "Scroll to browse"; visible: strip.contentWidth > strip.width }
                    ActionButton {
                        text: "Open folder"
                        symbol: "folder"
                        quiet: true
                        enabled: studio.session.length > 0 && studio.directory.toString().length > 0
                        implicitHeight: 27
                        onClicked: Qt.openUrlExternally(studio.directory)
                    }
                }
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Hint {
                        visible: studio.saved === 0
                        anchors.centerIn: parent
                        text: "Captured and imported photos will appear here"
                    }
                    ListView {
                        id: strip
                        anchors.fill: parent
                        clip: true
                        orientation: ListView.Horizontal
                        spacing: 9
                        model: studio.gallery
                        currentIndex: root.current
                        highlightRangeMode: ListView.NoHighlightRange
                        function revealCurrent() {
                            if (root.current >= 0 && root.current < count)
                                positionViewAtIndex(root.current, ListView.Contain)
                            else if (!count) positionViewAtBeginning()
                        }
                        onCountChanged: if (root.selected < 0) Qt.callLater(revealCurrent)
                        onCurrentIndexChanged: Qt.callLater(revealCurrent)
                        onWidthChanged: Qt.callLater(revealCurrent)
                        onHeightChanged: Qt.callLater(revealCurrent)
                        WheelHandler {
                            target: null
                            onWheel: event => {
                                const pixels = event.pixelDelta
                                const delta = pixels.x || pixels.y ||
                                    ((event.angleDelta.x || event.angleDelta.y) / 120) * strip.height * 1.5
                                if (delta && strip.contentWidth > strip.width) {
                                    strip.cancelFlick()
                                    strip.contentX = Math.min(strip.originX + strip.contentWidth - strip.width,
                                        Math.max(strip.originX,strip.contentX - delta))
                                    event.accepted = true
                                }
                            }
                        }
                        ScrollBar.horizontal: ScrollBar {}
                        delegate: Item {
                            required property int index
                            required property url photoUrl
                            height: strip.height - 5
                            width: height * 1.48
                            Image {
                                anchors.fill: parent
                                anchors.margins: 3
                                fillMode: Image.PreserveAspectFit
                                source: photoUrl
                                asynchronous: true
                                sourceSize.width: 240
                                autoTransform: true
                            }
                            Rectangle {
                                anchors.fill: parent
                                radius: 6
                                color: "transparent"
                                border.width: root.current === index ? 2 : 1
                                border.color: root.current === index ? root.accent : thumb.containsMouse ? root.muted : root.line
                            }
                            Rectangle {
                                x: 6; y: parent.height-height-6
                                width: 32; height: 18; radius: 4
                                color: "#b0000000"
                                Hint { text: (index+1).toString().padStart(2,"0"); anchors.centerIn: parent; color: "white"; font.pixelSize: 11 }
                            }
                            MouseArea {
                                id: thumb
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: { root.selected = index; root.modelView = false }
                            }
                        }
                    }
                }
            }
        }
    }
}
