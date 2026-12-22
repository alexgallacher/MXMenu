import AppKit

// The app runs on plain AppKit; SwiftUI is only used for the panel, while it's open.
// A SwiftUI `MenuBarExtra` would keep its whole view tree alive all day.
@main
@MainActor
enum MXMenuApp {
    private static let delegate = AppDelegate()

    static func main() {
        Snapshot.runIfRequested()
        let app = NSApplication.shared
        app.delegate = delegate
        // No Dock icon, even when run straight from Xcode / `swift run`.
        app.setActivationPolicy(.accessory)
        app.run()
    }
}

@MainActor
final class AppDelegate: NSObject, NSApplicationDelegate {
    private var statusItem: StatusItemController?

    func applicationDidFinishLaunching(_ notification: Notification) {
        let mouse = MouseController()
        let buttons = ButtonRemapper()
        let updater = Updater()
        mouse.gestureEnabled = buttons.gestureEnabled
        mouse.onGesturePress = { [weak buttons] in buttons?.performGesture() }
        buttons.onGestureMappingChanged = { [weak mouse] enabled in mouse?.gestureEnabled = enabled }
        updater.start()
        statusItem = StatusItemController(mouse: mouse, buttons: buttons, updater: updater)
    }
}
