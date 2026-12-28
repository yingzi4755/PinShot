import Cocoa
func runTests(){
    var gate = CapturePermission()
    var prompts = 0
    func denied() -> Bool { prompts += 1; return false }
    precondition(gate.check(granted: true, request: denied) == .capture && prompts == 0)
    precondition(gate.check(granted: false, request: denied) == .awaitSystem && prompts == 1)
    precondition(gate.check(granted: false, request: denied) == .explain && prompts == 1)
    precondition(gate.check(granted: true, request: denied) == .capture && prompts == 1)
    precondition(gate.check(granted: false, request: { true }) == .capture)
    print("Permission prompt routing passed")
    let ctx=CGContext(data:nil,width:1800,height:1000,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
    NSGraphicsContext.current=NSGraphicsContext(cgContext:ctx,flipped:false)
    ctx.setFillColor(NSColor.white.cgColor);ctx.fill(CGRect(x:0,y:0,width:1800,height:1000))
    let font=NSFont.monospacedSystemFont(ofSize:36,weight:.regular)
    drawText("中文测试 #2026  A_B_123",NSPoint(x:220,y:690),.black,font)
    drawText("SELECT item_id, price*2 FROM demo_table WHERE id >= 10 AND tag = 'A#1';",NSPoint(x:220,y:600),.black,font)
    let canvas=Canvas(ctx.makeImage()!,NSSize(width:900,height:500))
    canvas.selection=NSRect(x:85,y:150,width:815,height:250)
    let crop=canvas.result()!
    precondition(crop.width==1630 && crop.height==500)
    let png=imageData(crop,false)!,jpg=imageData(crop,true)!
    precondition(png.starts(with:[137,80,78,71]) && jpg.starts(with:[255,216]))
    precondition(NSBitmapImageRep(data:jpg)?.pixelsHigh==500)
    print("Retina crop and PNG/JPG passed")
    for t in Tool.allCases{
        let c=canvas.cell(t)
        precondition(canvas.hit(NSPoint(x:c.midX,y:c.midY))==t)
        precondition(NSImage(systemSymbolName:t.symbol,accessibilityDescription:nil) != nil,t.symbol)
    }
    print("Toolbar passed")
    canvas.draw(canvas.bounds)
    canvas.marks=[Mark(tool:.box,a:NSPoint(x:180,y:300),b:NSPoint(x:220,y:380)),Mark(tool:.text,a:NSPoint(x:130,y:200),b:.zero,text:"备注")]
    precondition(imageData(canvas.result()!,false) != png)
    print("Markup passed")
    do{
        let s=try readImage(crop)
        print("OCR:",s)
        precondition(s.contains("SELECT") && s.contains("中文"))
    }catch{fatalError(error.localizedDescription)}
    func mouse(_ type:NSEvent.EventType,_ x:CGFloat,_ y:CGFloat)->NSEvent {
        NSEvent.mouseEvent(with:type,location:NSPoint(x:x,y:y),modifierFlags:[],timestamp:0,windowNumber:0,context:nil,eventNumber:0,clickCount:1,pressure:0)!
    }
    canvas.mouseDown(with:mouse(.leftMouseDown,35,55))
    canvas.mouseDragged(with:mouse(.leftMouseDragged,520,360))
    canvas.mouseUp(with:mouse(.leftMouseUp,520,360))
    precondition(canvas.selection == NSRect(x:35,y:55,width:485,height:305))
    canvas.mouseDown(with:mouse(.leftMouseDown,520,360))
    canvas.mouseUp(with:mouse(.leftMouseUp,550,400))
    precondition(canvas.selection.width==515)
    canvas.action(.text)
    canvas.mouseDown(with:mouse(.leftMouseDown,125,140))
    canvas.field!.stringValue="测试"
    canvas.finishText()
    let original=canvas.marks[0].a
    canvas.mouseDown(with:mouse(.leftMouseDown,127,140))
    canvas.mouseUp(with:mouse(.leftMouseUp,137,155))
    precondition(canvas.marks[0].a.x==original.x+10)
    canvas.action(.undo)
    precondition(canvas.marks.isEmpty)
    print("Selection, resize, text drag and undo passed")
    print("PASS")
}
