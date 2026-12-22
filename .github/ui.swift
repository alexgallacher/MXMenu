import CoreGraphics
import Foundation
var wins: [(CGRect, Int)] = []
for w in CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as! [[String: Any]] where w["kCGWindowOwnerName"] as? String == "MXMenu" {
    wins.append((CGRect(dictionaryRepresentation: w["kCGWindowBounds"] as! CFDictionary)!, w["kCGWindowLayer"] as! Int))
}
func click(_ p: CGPoint) {
    for t in [CGEventType.mouseMoved, .leftMouseDown, .leftMouseUp] {
        CGEvent(mouseEventSource: nil, mouseType: t, mouseCursorPosition: p, mouseButton: .left)!.post(tap: .cghidEventTap); usleep(60000)
    }
}
let panel = wins.first { $0.0.width > 300 && $0.0.height > 100 }?.0
switch CommandLine.arguments[1] {
case "list": print("  windows:", wins.map { "\(Int($0.0.minX)),\(Int($0.0.minY)) \(Int($0.0.width))x\(Int($0.0.height)) L\($0.1)" })
case "picker": if let p = panel { click(CGPoint(x: p.maxX - 70, y: p.minY + 379)) }
case "outside": click(CGPoint(x: 200, y: 600))
case "item": if let i = wins.first(where: { $0.0.height < 50 })?.0 { click(CGPoint(x: i.midX, y: i.midY)) }
case "esc": for d in [true, false] { CGEvent(keyboardEventSource: nil, virtualKey: 53, keyDown: d)!.post(tap: .cghidEventTap); usleep(30000) }
default: break
}
