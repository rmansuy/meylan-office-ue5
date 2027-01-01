// Makes the poster of the first screen, Import/menu/wanted.png, from the picture of Lolo's face:
// old paper with torn edges, and words and a picture printed on it in brown ink.
// Usage, from the folder of the project: swift tools/make_poster.swift
// Then bring it into Content with: tools/make_assets.sh import
import CoreGraphics
import CoreText
import Foundation
import ImageIO

let W = 960, H = 1320, w = CGFloat(W), h = CGFloat(H)
let rgb = CGColorSpace(name: CGColorSpace.sRGB)!, gray = CGColorSpace(name: CGColorSpace.genericGrayGamma2_2)!

// --- chance, always the same
func chance(_ x: Int, _ y: Int, _ seed: Int) -> Double {
    var n = UInt64(bitPattern: Int64(x &* 374761393 &+ y &* 668265263 &+ seed &* 2147483647))
    n = (n ^ (n >> 13)) &* 1274126177
    return Double((n ^ (n >> 16)) & 0xFFFFFF) / Double(0xFFFFFF)
}
func noise(_ x: Double, _ y: Double, _ seed: Int) -> Double {
    let i = Int(x.rounded(.down)), j = Int(y.rounded(.down)), u = x - Double(i), v = y - Double(j)
    let a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v)
    return (chance(i, j, seed) * (1 - a) + chance(i + 1, j, seed) * a) * (1 - b) + (chance(i, j + 1, seed) * (1 - a) + chance(i + 1, j + 1, seed) * a) * b
}
func cloud(_ x: Double, _ y: Double, _ seed: Int, _ octaves: Int = 5) -> Double {  // from 0 to 1
    var sum = 0.0, part = 0.5, k = 1.0
    for o in 0..<octaves { sum += part * noise(x * k, y * k, seed + o); part /= 2; k *= 2 }
    return sum / (1 - pow(0.5, Double(octaves)))
}
func smooth(_ from: Double, _ to: Double, _ x: Double) -> Double { let t = min(1, max(0, (x - from) / (to - from))); return t * t * (3 - 2 * t) }

// --- layers: how much ink, from 0 to 1, the first row at the top
func layer(_ draw: (CGContext) -> Void) -> [Double] {
    var data = [UInt8](repeating: 0, count: W * H)
    data.withUnsafeMutableBytes { bytes in
        let c = CGContext(data: bytes.baseAddress, width: W, height: H, bitsPerComponent: 8, bytesPerRow: W, space: gray, bitmapInfo: CGImageAlphaInfo.none.rawValue)!
        c.setFillColor(gray: 1, alpha: 1); c.setStrokeColor(gray: 1, alpha: 1)
        draw(c)
    }
    return data.map { Double($0) / 255 }
}
func write(_ c: CGContext, _ words: String, _ font: String, _ size: CGFloat, _ y: CGFloat, width: CGFloat? = nil, x: CGFloat = 480, spread: CGFloat = 0) {
    let style: [NSAttributedString.Key: Any] = [.init(kCTFontAttributeName as String): CTFontCreateWithName(font as CFString, size, nil),
                                                .init(kCTForegroundColorAttributeName as String): CGColor(gray: 1, alpha: 1), .init(kCTKernAttributeName as String): spread]
    let line = CTLineCreateWithAttributedString(NSAttributedString(string: words, attributes: style))
    let long = CGFloat(CTLineGetTypographicBounds(line, nil, nil, nil)) - spread
    c.saveGState()
    c.translateBy(x: x, y: y)
    if let width { c.scaleBy(x: width / long, y: 1) }
    c.textPosition = CGPoint(x: -long / 2, y: 0)
    CTLineDraw(line, c)
    c.restoreGState()
}

let frame = CGRect(x: 250, y: 560, width: 460, height: 500)  // of the picture, from the bottom

let words = layer { c in
    c.setLineWidth(9); c.stroke(CGRect(x: 52, y: 52, width: w - 104, height: h - 104))
    c.setLineWidth(3); c.stroke(CGRect(x: 66, y: 66, width: w - 132, height: h - 132))
    write(c, "WANTED", "Superclarendon-Black", 180, 1096, width: 700)
    for side in [CGFloat(0), 1] {  // ornaments beside the picture
        let x = side == 0 ? CGFloat(158) : w - 158
        for i in 0..<5 {
            let y = 650 + CGFloat(i) * 80, r: CGFloat = i == 2 ? 30 : 15
            c.move(to: CGPoint(x: x, y: y + r)); c.addLine(to: CGPoint(x: x + r * 0.6, y: y)); c.addLine(to: CGPoint(x: x, y: y - r)); c.addLine(to: CGPoint(x: x - r * 0.6, y: y)); c.closePath(); c.fillPath()
        }
        c.fill(CGRect(x: x - 1.5, y: 610, width: 3, height: 400))
    }
    c.setLineWidth(8); c.stroke(frame.insetBy(dx: -10, dy: -10)); c.setLineWidth(2.5); c.stroke(frame.insetBy(dx: -20, dy: -20))
    write(c, "LITTLE LOLO", "Superclarendon-Black", 92, 448, width: 690)
    c.fill(CGRect(x: 130, y: 424, width: 700, height: 4))
    write(c, "HEAD OF IT  -  KEEPER OF THE PASSWORDS", "Superclarendon-Bold", 31, 378, width: 740)
    write(c, "ALIVE, WITH FULL ACCESS", "Superclarendon-Black", 46, 312, width: 700)
    write(c, "Crime: reported 42 phishing emails", "Superclarendon-Regular", 27, 112, width: 560)
}
let reward = layer { c in
    write(c, "REWARD", "Superclarendon-Black", 54, 238, width: 300, spread: 4)
    write(c, "1,000,000 STOLEN COOKIES", "Superclarendon-Black", 50, 172, width: 730)
}
let stamp = layer { c in
    c.translateBy(x: 724, y: 588); c.rotate(by: 0.20)
    c.setLineWidth(8); c.stroke(CGRect(x: -185, y: -24, width: 370, height: 92))
    write(c, "ROOT ACCESS", "Impact", 66, -4, x: 0, spread: 3)
}

// --- the picture: the face, cut out along its outline, on a drawn shirt
let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: "Import/characters/lolo.png") as CFURL, nil)!
let face = CGImageSourceCreateImageAtIndex(source, 0, nil)!
let outline: [(CGFloat, CGFloat)] = [(350, 18), (430, 22), (510, 50), (585, 105), (640, 175), (682, 265), (684, 350), (650, 440), (640, 530), (628, 590), (604, 650), (572, 765), (540, 850), (500, 925),
                                     (430, 970), (345, 974), (290, 925), (225, 840), (160, 735), (118, 625), (95, 590), (88, 520), (70, 440), (28, 375), (22, 290), (50, 205), (95, 130), (200, 55), (280, 28)]
let tall: CGFloat = 412, wide = tall * 707 / 1000, left = frame.midX - wide / 2, top = frame.maxY - 14  // of the face
func onFace(_ p: (CGFloat, CGFloat)) -> CGPoint {  // a little inside, so that nothing of what was behind the hair stays
    CGPoint(x: left + (353 + (p.0 - 353) * 0.975) / 707 * wide, y: top - (500 + (p.1 - 500) * 0.98) / 1000 * tall)
}
let cut = layer { c in
    let shape = CGMutablePath()
    for (i, p) in outline.enumerated() {  // round corners
        let a = onFace(p), b = onFace(outline[(i + 1) % outline.count]), middle = CGPoint(x: (a.x + b.x) / 2, y: (a.y + b.y) / 2)
        if i == 0 { shape.move(to: middle) } else { shape.addQuadCurve(to: middle, control: a) }
    }
    let a = onFace(outline[0]), b = onFace(outline[1]); shape.addQuadCurve(to: CGPoint(x: (a.x + b.x) / 2, y: (a.y + b.y) / 2), control: a)
    c.addPath(shape); c.fillPath()
}
let light = layer { c in  // how light each point of the picture is
    c.setFillColor(gray: 0.80, alpha: 1); c.fill(frame)
    c.clip(to: frame)
    let x = frame.midX, y = frame.minY
    c.setFillColor(gray: 0.42, alpha: 1); c.fill(CGRect(x: x - 62, y: y + 30, width: 124, height: 130))  // the neck, in the shade
    c.setFillColor(gray: 0.66, alpha: 1)  // the shoulders
    c.move(to: CGPoint(x: x - 230, y: y)); c.addCurve(to: CGPoint(x: x - 62, y: y + 124), control1: CGPoint(x: x - 218, y: y + 84), control2: CGPoint(x: x - 130, y: y + 92))
    c.addLine(to: CGPoint(x: x, y: y + 30)); c.addLine(to: CGPoint(x: x + 62, y: y + 124)); c.addCurve(to: CGPoint(x: x + 230, y: y), control1: CGPoint(x: x + 130, y: y + 92), control2: CGPoint(x: x + 218, y: y + 84)); c.fillPath()
    for side in [CGFloat(-1), 1] {  // the collar
        c.setFillColor(gray: 0.84, alpha: 1); c.setStrokeColor(gray: 0.2, alpha: 1); c.setLineWidth(3)
        c.move(to: CGPoint(x: x + side * 72, y: y + 140)); c.addLine(to: CGPoint(x: x, y: y + 44)); c.addLine(to: CGPoint(x: x + side * 56, y: y + 12)); c.addLine(to: CGPoint(x: x + side * 106, y: y + 104)); c.closePath(); c.drawPath(using: .fillStroke)
    }
    c.interpolationQuality = .high
    c.saveGState(); c.beginPath()
    for (i, p) in outline.enumerated() { i == 0 ? c.move(to: onFace(p)) : c.addLine(to: onFace(p)) }
    c.closePath(); c.clip(); c.draw(face, in: CGRect(x: left, y: top - tall, width: wide, height: tall)); c.restoreGState()
}

// --- everything on the paper
var out = [UInt8](repeating: 0, count: W * H * 4)
func blend(_ a: [Double], _ b: [Double], _ k: Double) -> [Double] { zip(a, b).map { $0 * (1 - k) + $1 * k } }
let ink = [0.17, 0.085, 0.035], red = [0.56, 0.07, 0.045]
for y in 0..<H {
    for x in 0..<W {
        let i = y * W + x, X = Double(x), Y = Double(y)
        // Torn edges, and darker near them.
        let edge = min(min(X, Double(W - 1 - x)), min(Y, Double(H - 1 - y)))
        let along = cloud(X / 34, Y / 34, 7, 5), torn = 6 + 20 * along * along + (cloud(X / 150, Y / 150, 12, 2) > 0.64 ? 12 * smooth(0.64, 0.8, cloud(X / 150, Y / 150, 12, 2)) : 0)
        let alpha = smooth(0, 1.6, edge - torn)
        let old = cloud(X / 260, Y / 260, 21), grain = cloud(X / 5, Y / 5, 33, 3), fibre = noise(X / 26, Y / 1.7, 41)
        var paper = blend([0.90, 0.79, 0.57], [0.72, 0.55, 0.33], smooth(0.35, 0.72, old) * 0.75)
        paper = blend(paper, [0.36, 0.20, 0.09], 0.78 * (1 - smooth(0, 70, edge - torn)) * (0.45 + 0.55 * cloud(X / 60, Y / 60, 55, 3)))
        var shade = 0.90 + 0.14 * grain + 0.05 * (fibre - 0.5)
        // Folded in four once: a dark line beside a light one, and less ink there.
        var worn = 0.0
        for (d, s) in [(X - 486 - 5 * noise(Y / 90, 1, 61), 0), (Y - 668 - 5 * noise(X / 90, 2, 62), 1)] {
            shade += 0.10 * exp(-pow((d + 2.5) / 2.2, 2)) - 0.16 * exp(-pow((d - 1.5) / 2.0, 2)) - 0.05 * exp(-abs(d) / 26) * (d > 0 ? 1 : 0)
            worn = max(worn, exp(-pow(d / 2.6, 2)) * (0.35 + 0.65 * noise(X / 7, Y / 7, 63 + s)))
        }
        // The ring of a mug of coffee.
        let ring = hypot(X - 196, Y - 1060), round = atan2(Y - 1060, X - 196), thick = 5 + 5 * noise(round * 3 + 20, 1, 71)
        let coffee = max(0, 1 - abs(ring - 92) / thick) * (0.35 + 0.65 * noise(round * 2.2 + 20, 5, 72)) * 0.55 + (ring < 90 ? 0.07 : 0)
        paper = blend(paper, [0.34, 0.18, 0.07], coffee)
        var color = paper.map { $0 * shade }
        // The ink is missing here and there.
        let hold = (1 - 0.85 * worn) * (0.80 + 0.20 * smooth(0.28, 0.5, cloud(X / 9, Y / 9, 81, 4))) * (1 - 0.75 * smooth(0.66, 0.80, cloud(X / 13, Y / 13, 91, 4)))
        let fromTop = CGRect(x: frame.minX, y: h - frame.maxY, width: frame.width, height: frame.height)
        if fromTop.contains(CGPoint(x: x, y: y)) {
            // Lines, thicker where it is dark, as in an engraving, over a soft print.
            let inside = cut[i]
            var l = light[i]
            l -= (1 - inside) * 0.34 * smooth(0.3, 1.1, hypot((X - Double(fromTop.midX)) / 230, (Y - Double(fromTop.midY)) / 250))
            l = smooth(0.08, 0.84, l)
            let wave = Y + 3.2 * sin(X / 21) + (1 - l) * 2, line = abs((wave / 4.4).truncatingRemainder(dividingBy: 1) - 0.5) * 2
            let lines = smooth(-0.22, 0.22, (1 - l) * 1.12 - line)
            let dark = min(1, 0.62 * pow(1 - l, 1.15) + 0.36 * lines)
            color = blend(color, ink, dark * (hold + (0.94 - hold) * 0.8 * inside))  // the face is less worn
        }
        color = blend(color, ink, words[i] * hold * 0.93)
        color = blend(color, red, reward[i] * hold * 0.90)
        let wet = smooth(0.30, 0.52, cloud(X / 11, Y / 11, 95, 4))
        color = blend(color, [0.66, 0.05, 0.04], stamp[i] * (0.45 + 0.45 * wet))
        // Two nails.
        for nail in [(95.0, 97.0), (Double(W) - 96, 94.0)] {
            let d = hypot(X - nail.0, Y - nail.1), under = hypot(X - nail.0 - 5, Y - nail.1 - 8)
            color = color.map { $0 * (1 - 0.55 * (1 - smooth(8, 22, under))) }
            let shine = 0.30 + 0.45 * max(0, 1 - hypot(X - nail.0 + 4, Y - nail.1 + 5) / 9)
            color = blend(color, [shine, shine * 0.96, shine * 0.90], 1 - smooth(11, 12.5, d))
        }
        for k in 0..<3 { out[i * 4 + k] = UInt8(min(1, max(0, color[k])) * alpha * 255) }
        out[i * 4 + 3] = UInt8(alpha * 255)
    }
}
let made = out.withUnsafeMutableBytes { CGContext(data: $0.baseAddress, width: W, height: H, bitsPerComponent: 8, bytesPerRow: W * 4, space: rgb, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!.makeImage()! }
let target = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "Import/menu/wanted.png"
let file = CGImageDestinationCreateWithURL(URL(fileURLWithPath: target) as CFURL, "public.png" as CFString, 1, nil)!
CGImageDestinationAddImage(file, made, nil)
print(CGImageDestinationFinalize(file) ? "MADE \(target)" : "FAILED")
