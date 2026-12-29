// Run from the checkout root with swift SourceArt/Armies/HeightSheets.swift
import AppKit

let folder = "docs/images/scale"
let pixels: CGFloat = 3
let ink = NSColor(red: 0.1, green: 0.15, blue: 0.19, alpha: 1)
let rows = try String(contentsOfFile: folder + "/README.md", encoding: .utf8)
    .split(separator: "\n").filter { $0.hasPrefix("| ") }.dropFirst()
    .map { $0.split(separator: "|").map { $0.trimmingCharacters(in: .whitespaces) } }

func label(_ text: String, _ x: CGFloat, _ y: CGFloat, _ size: CGFloat,
           _ color: NSColor, align: CGFloat = 0.5) -> CGFloat {
    let attributes: [NSAttributedString.Key: Any] = [
        .font: NSFont.systemFont(ofSize: size, weight: .semibold), .foregroundColor: color]
    let box = text.size(withAttributes: attributes)
    text.draw(at: NSPoint(x: x - align * box.width, y: y - box.height/2), withAttributes: attributes)
    return box.width
}

func rule(_ x: CGFloat, _ y: CGFloat, _ width: CGFloat, _ height: CGFloat, _ color: NSColor) {
    color.setFill()
    NSRect(x: x, y: y, width: width, height: height).fill()
}

for (army, title, rgb) in [("dwarves", "Dwarves", 0x185088), ("orcs-goblins", "Orcs & Goblins", 0x993523),
                           ("elves", "Elves", 0x236442), ("humans", "Humans", 0x683384),
                           ("undead", "Undead", 0x176266)] {
    let accent = NSColor(srgbRed: CGFloat(rgb >> 16)/255, green: CGFloat(rgb >> 8 & 255)/255,
                         blue: CGFloat(rgb & 255)/255, alpha: 1)
    let units = rows.filter { $0[0] == army }
    let columns = units.map { row -> CGFloat in
        let v = row.map { CGFloat(Double($0) ?? 0) }
        let figure = (v[5]-v[4]) * pixels * v[2] / (v[7]-v[6])
        let name = row[1].size(withAttributes: [.font: NSFont.systemFont(ofSize: 36, weight: .semibold)])
        return ceil(max(figure, name.width) + 60)
    }
    let width = max(4560, columns.reduce(0,+) + 240)
    let extra = (width - 240 - columns.reduce(0,+)) / CGFloat(units.count)
    let canvas = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(width), pixelsHigh: 1720,
        bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
        colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: canvas)
    NSGraphicsContext.current?.imageInterpolation = .high
    rule(0, 0, width, 1720, .white)
    rule(0, 1704, width, 16, accent)
    _ = label(title, 120, 1615, 76, accent, align: 0)
    let note = army == "humans" ? "DRAFT FRONT VIEWS" : "FRONT VIEWS"
    _ = label("UNIT HEIGHTS     /     \(note)     /     25 CM GRID", width-120, 1615, 34, ink, align: 1)
    let floor: CGFloat = 210
    for cm in stride(from: 0, through: 400, by: 25) {
        let y = floor + CGFloat(cm)*pixels
        let major = cm % 100 == 0
        rule(104, y, width-208, major ? 3 : 1, ink.withAlphaComponent(major ? 0.24 : 0.15))
        for x in [CGFloat(54), width-54] {
            _ = label(String(cm), x, y, major ? 32 : 27, ink)
        }
    }
    var start: CGFloat = 120
    for (row, column) in zip(units, columns) {
        let path = FileManager.default.fileExists(atPath: folder + "/" + row[3] + ".png")
            ? folder : "docs/images/units/\(army)/turnarounds"
        let source = NSImage(contentsOfFile: "\(path)/\(row[3]).png")!
        let rep = source.representations[0]
        source.size = NSSize(width: rep.pixelsWide, height: rep.pixelsHigh)
        let v = row.map { CGFloat(Double($0) ?? 0) }
        let height = pixels * v[2]
        let scale = height / (v[7]-v[6])
        let center = start + (column + extra)/2
        let crop = NSRect(x: v[4], y: source.size.height-v[7], width: v[5]-v[4], height: v[7])
        precondition(v[6] >= 0 && scale > 0 && crop.maxX <= source.size.width && crop.minY >= 0)
        let rect = NSRect(x: center-crop.width*scale/2, y: floor,
                          width: crop.width*scale, height: crop.height*scale)
        precondition(rect.maxY < 1520, "Extend the grid for \(row[1])")
        source.draw(in: rect, from: crop, operation: .multiply, fraction: 1)
        rule(center-64, floor+height, 128, 5, accent)
        _ = label(row[1], center, 146, 36, ink)
        _ = label(row[2] + " cm", center, 73, 56, accent)
        start += column + extra
    }
    rule(104, floor-3, width-208, 4, ink)
    try canvas.representation(using: .png, properties: [:])!.write(to:
        URL(fileURLWithPath: "\(folder)/\(army).png"), options: .atomic)
    print(title, units.count, Int(width))
}
