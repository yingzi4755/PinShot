import Cocoa
let folder=URL(fileURLWithPath:CommandLine.arguments[1])
for n in [16,32,128,256,512]{
    for scale in [1,2] {
        let size=n*scale
        let c=CGContext(data:nil,width:size,height:size,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        c.scaleBy(x:CGFloat(size)/1024,y:CGFloat(size)/1024)
        c.addPath(CGPath(roundedRect:CGRect(x:88,y:88,width:848,height:848),cornerWidth:194,cornerHeight:194,transform:nil));c.clip()
        let palette=[CGColor(red:0.15,green:0.68,blue:1,alpha:1),CGColor(red:0.06,green:0.25,blue:0.87,alpha:1)]
        c.drawLinearGradient(CGGradient(colorsSpace:CGColorSpaceCreateDeviceRGB(),colors:palette as CFArray,locations:[0,1])!,start:CGPoint(x:350,y:936),end:CGPoint(x:648,y:88),options:[.drawsAfterEndLocation,.drawsBeforeStartLocation])
        c.setStrokeColor(NSColor.white.cgColor);c.setLineWidth(62);c.setLineCap(.round)
        for _ in 0..<4 {
            c.move(to:CGPoint(x:252,y:390));c.addLine(to:CGPoint(x:252,y:318))
            c.addQuadCurve(to:CGPoint(x:318,y:252),control:CGPoint(x:252,y:252));c.addLine(to:CGPoint(x:390,y:252));c.strokePath()
            c.translateBy(x:1024,y:0);c.rotate(by:.pi/2)
        }
        c.setFillColor(NSColor.white.cgColor)
        c.addPath(CGPath(roundedRect:CGRect(x:390,y:424,width:244,height:176),cornerWidth:38,cornerHeight:38,transform:nil));c.fillPath()
        let name="icon_\(n)x\(n)"+(scale==2 ? "@2x":"")+".png"
        try NSBitmapImageRep(cgImage:c.makeImage()!).representation(using:.png,properties:[:])!.write(to:folder.appendingPathComponent(name))
    }
}
