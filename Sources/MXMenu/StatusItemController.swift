import AppKit
import Combine
import SwiftUI

/// The menu bar item (mouse symbol and battery percentage) and the panel it opens.
/// The panel is built on each open and released on close, so nothing is laid out or drawn in between.
@MainActor
final class StatusItemController: NSObject, NSWindowDelegate {
    private let item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
    private let mouse: MouseController
    private let buttons: ButtonRemapper
    private let updater: Updater

    private var panel: MenuPanel?
    private var topLeft = NSPoint.zero
    private var outsideClicks: Any?
    private var closedAt: TimeInterval = 0
    private var titleUpdates: AnyCancellable?

    init(mouse: MouseController, buttons: ButtonRemapper, updater: Updater) {
        self.mouse = mouse
        self.buttons = buttons
        self.updater = updater
        super.init()

        if let button = item.button {
            button.image = NSImage(systemSymbolName: "computermouse", accessibilityDescription: "MXMenu")
            button.imagePosition = .imageLeading
            button.target = self
            button.action = #selector(toggle)
            button.sendAction(on: [.leftMouseDown, .rightMouseDown])
        }
        titleUpdates = mouse.$state.combineLatest(mouse.$battery)
            .map { state, battery in
                guard state == .connected, let battery else { return "" }
                return "\(battery.percent)%"
            }
            .removeDuplicates()
            .sink { [weak self] title in self?.item.button?.title = title }
    }

    @objc private func toggle() {
        if panel != nil {
            close()
        } else if ProcessInfo.processInfo.systemUptime - closedAt > 0.3 {
            // Otherwise this same click just closed the panel by taking focus away from it.
            open()
        }
    }

    private func open() {
        guard let button = item.button, let anchor = button.window else { return }
        mouse.panelWillOpen()
        buttons.panelWillOpen()

        let host = NSHostingController(rootView: PanelRoot()
            .environmentObject(mouse)
            .environmentObject(buttons)
            .environmentObject(updater))
        host.sizingOptions = .preferredContentSize

        let panel = MenuPanel(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel],
                              backing: .buffered, defer: true)
        panel.isReleasedWhenClosed = false
        panel.isOpaque = false
        panel.backgroundColor = .clear
        panel.hasShadow = true
        panel.level = .statusBar
        panel.collectionBehavior = [.moveToActiveSpace, .fullScreenAuxiliary]
        panel.animationBehavior = .utilityWindow
        panel.onCancel = { [weak self] in self?.close() }
        panel.contentViewController = host
        panel.setContentSize(host.view.fittingSize)

        // Below the menu bar item, nudged to stay on its screen.
        var x = anchor.frame.minX
        if let screen = anchor.screen?.visibleFrame {
            x = max(screen.minX + 8, min(x, screen.maxX - panel.frame.width - 8))
        }
        topLeft = NSPoint(x: x, y: anchor.frame.minY - 5)
        panel.setFrameTopLeftPoint(topLeft)
        panel.delegate = self
        self.panel = panel

        panel.makeKeyAndOrderFront(nil)
        // AppKit clears the highlight when the click ends, so set it after that.
        DispatchQueue.main.async { [weak self] in self?.item.button?.highlight(self?.panel != nil) }
        outsideClicks = NSEvent.addGlobalMonitorForEvents(matching: [.leftMouseDown, .rightMouseDown]) { [weak self] _ in
            MainActor.assumeIsolated { self?.close() }
        }
    }

    private func close() {
        guard let panel else { return }
        self.panel = nil
        closedAt = ProcessInfo.processInfo.systemUptime
        if let outsideClicks { NSEvent.removeMonitor(outsideClicks) }
        outsideClicks = nil
        item.button?.highlight(false)
        panel.delegate = nil
        panel.orderOut(nil)
        // We may be inside one of the panel's own callbacks, so take it apart on the next turn.
        DispatchQueue.main.async {
            panel.contentViewController = nil
            panel.close()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 1) {
            // Hand the memory the panel used back to the system.
            malloc_zone_pressure_relief(nil, 0)
        }
    }

    func windowDidResignKey(_ notification: Notification) { close() }

    /// Rows appear and disappear while the panel is open; keep its top edge under the menu bar.
    func windowDidResize(_ notification: Notification) {
        panel?.setFrameTopLeftPoint(topLeft)
        panel?.invalidateShadow()
    }
}

/// Takes keyboard focus without activating the app, and closes on Escape.
private final class MenuPanel: NSPanel {
    var onCancel: (() -> Void)?

    override var canBecomeKey: Bool { true }
    override func cancelOperation(_ sender: Any?) { onCancel?() }
}

/// The panel with the rounded window shape that `MenuBarExtra` used to provide.
private struct PanelRoot: View {
    var body: some View {
        let shape = RoundedRectangle(cornerRadius: 12, style: .continuous)
        MenuView()
            .clipShape(shape)
            .overlay(shape.strokeBorder(Theme.border))
    }
}
