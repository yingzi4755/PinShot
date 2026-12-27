// Render the production selection toolbar on invented data. No desktop capture.
import Cocoa

func renderDemo() throws {
    let folder = URL(fileURLWithPath: CommandLine.arguments[1])
    let size = CGSize(width: 840, height: 450)
    func context() -> CGContext {
        let c = CGContext(data:nil,width:840,height:450,bitsPerComponent:8,bytesPerRow:0,
                          space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
        NSGraphicsContext.current = NSGraphicsContext(cgContext:c, flipped:false)
        return c
    }
    let base = context()
    let dark = NSColor(calibratedRed:0.08,green:0.15,blue:0.27,alpha:1)
    let grey = NSColor(calibratedRed:0.32,green:0.4,blue:0.54,alpha:1)
    let bg = NSColor(calibratedRed:0.89,green:0.93,blue:0.99,alpha:1)
    rounded(CGRect(origin:.zero,size:size),0,bg)
    rounded(CGRect(x:54,y:42,width:732,height:366),16,.white)
    for i in 0..<3 {rounded(CGRect(x:76+i*19,y:380,width:11,height:11),6,[NSColor.systemRed,.systemYellow,.systemGreen][i])}
    let ui=NSFont.systemFont(ofSize:14,weight:.medium)
    drawText("Notebook     /     Stock check",CGPoint(x:318,y:377),grey,ui)
    drawText("Inventory",CGPoint(x:350,y:302),dark,.systemFont(ofSize:28,weight:.bold))
    let rows=[["ITEM","SKU","IN STOCK"],["Notebook","NB_104","126"],["Pencil","PC_205","84"],["Marker","MK_306","32"]]
    for (i,row) in rows.enumerated(){
        let y=244-i*45
        if i==0{rounded(CGRect(x:101,y:y-10,width:637,height:39),6,bg)}
        for j in 0...2 {
            drawText(row[j],CGPoint(x:[117,335,597][j],y:y),i==0 ? grey:dark,i==0 ? ui:.monospacedSystemFont(ofSize:17,weight:.medium))
        }
        rounded(CGRect(x:104,y:y-13,width:632,height:1),0,bg)
    }
    let source=base.makeImage()!
    let canvas=Canvas(source,size)
    for i in 0..<76 {
        try autoreleasepool {
            let c=context()
            let t=min(1,max(0,Double(i-5)/14))
            let s=CGRect(x:90,y:89+191*(1-t),width:660*t,height:191*t)
            canvas.selection=s
            canvas.drag=t<1 ? .new:.none
            canvas.hover = (23...29).contains(i) ? .box : (46...52).contains(i) ? .pin:nil
            if i>=30 {canvas.active = .box}
            let a=CGPoint(x:580,y:141)
            let b=CGPoint(x:580+93*min(1,Double(max(0,i-32))/9),y:141-37*min(1,Double(max(0,i-32))/9))
            if i>=33{canvas.marks=[Mark(tool:.box,a:a,b:b)]}
            if i<53{
                canvas.draw(canvas.bounds)
                let point = i<23 ? CGPoint(x:s.maxX,y:s.minY) : i<30 ? CGPoint(x:273,y:56) : i<46 ? b:CGPoint(x:613,y:56)
                rounded(CGRect(x:point.x-10,y:point.y-10,width:20,height:20),10,blue.withAlphaComponent(0.28))
                rounded(CGRect(x:point.x-4,y:point.y-4,width:8,height:8),4,blue)
            } else {
                rounded(CGRect(origin:.zero,size:size),0,dark)
                drawText("PinShot",CGPoint(x:65,y:362),.white,.systemFont(ofSize:25,weight:.bold))
                drawText("Pinned  ·  Double-click to dismiss",CGPoint(x:65,y:332),bg,.systemFont(ofSize:17))
                let u=min(1,Double(i-53)/10)
                let dest=CGRect(x:90+32*u,y:89+14*u,width:660,height:191)
                c.draw(canvas.result()!,in:dest)
                c.setStrokeColor(blue.cgColor);c.setLineWidth(2);c.stroke(dest)
            }
            try imageData(c.makeImage()!,false)!.write(to:folder.appendingPathComponent(String(format:"%03d.png",i)))
        }
    }
}
