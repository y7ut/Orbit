import AppKit
let data = try Data(contentsOf: URL(fileURLWithPath:"icon.svg"))
guard let img = NSImage(data:data), let bmp = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:144,pixelsHigh:144,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0), let ctx=NSGraphicsContext(bitmapImageRep:bmp) else {fatalError("SVG rasterizer unavailable")}
NSGraphicsContext.saveGraphicsState()
NSGraphicsContext.current=ctx
img.draw(in:NSRect(x:0,y:0,width:144,height:144))
NSGraphicsContext.restoreGraphicsState()
try bmp.representation(using:.png,properties:[:])!.write(to: URL(fileURLWithPath:"build/rendered-icon.png"))
