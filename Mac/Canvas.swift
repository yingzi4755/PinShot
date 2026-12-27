import Cocoa
enum Tool:Int,CaseIterable {
    case box,oval,arrow,mosaic,text,pen,undo,ocr,pin,save,cancel,copy
    var symbol:String{["rectangle","circle","arrow.up.right","square.grid.3x3.fill","textformat","pencil","arrow.uturn.backward","text.viewfinder","pin","square.and.arrow.down","xmark","checkmark"][rawValue]}
    var tip:String{["矩形","椭圆","箭头","马赛克","添加文字","画笔","撤销  ⌘Z","识字  O","置顶  P","保存  ⌘S","取消  Esc","复制图片  ⌘C"][rawValue]}
}
func spanRect(_ a:NSPoint,_ b:NSPoint)->NSRect{NSRect(x:min(a.x,b.x),y:min(a.y,b.y),width:abs(a.x-b.x),height:abs(a.y-b.y))}
func clamp(_ x:CGFloat,_ lo:CGFloat,_ hi:CGFloat)->CGFloat{max(lo,min(x,hi))}
let annotationFont=NSFont.systemFont(ofSize:18,weight:.medium)
struct Mark {
    var tool:Tool
    var a,b:NSPoint
    var path:[NSPoint]=[]
    var text=""
    var textRect:NSRect {
        NSRect(origin:a,size:(text as NSString).size(withAttributes:[.font:annotationFont]))
    }
}
final class Canvas:NSView,NSTextFieldDelegate{
    let cg:CGImage
    var selection=NSRect.zero
    var marks=[Mark]()
    var active:Tool?
    var hover:Tool?
    var field:NSTextField?
    var start=NSPoint.zero,original=NSRect.zero
    enum Drag {case none,new,move,resize(Int),drawing,text(Int),edit}
    var drag=Drag.none
    var sx:CGFloat{CGFloat(cg.width)/bounds.width}
    var sy:CGFloat{CGFloat(cg.height)/bounds.height}
    var ready:Bool{selection.width>=3 && selection.height>=3}
    var idle:Bool{if case .none=drag{return true};return false}
    override var acceptsFirstResponder:Bool{true}
    init(_ image:CGImage,_ size:NSSize){
        cg=image;super.init(frame:NSRect(origin:.zero,size:size))
    }
    required init?(coder:NSCoder){fatalError()}
    var handles:[NSPoint]{
        let s=selection
        return [(s.minX,s.minY),(s.midX,s.minY),(s.maxX,s.minY),(s.maxX,s.midY),(s.maxX,s.maxY),(s.midX,s.maxY),(s.minX,s.maxY),(s.minX,s.midY)].map{NSPoint(x:$0.0,y:$0.1)}
    }
    func handle(_ p:NSPoint)->Int?{handles.firstIndex{abs($0.x-p.x)<6 && abs($0.y-p.y)<6}}
    var bar:NSRect {
        let width:CGFloat=504
        var y=selection.minY-55
        if y<6{y=selection.maxY+10}
        if y>bounds.height-50{y=8}
        return NSRect(x:clamp(selection.maxX-width,6,bounds.width-width-6),y:y,width:width,height:44)
    }
    func cell(_ t:Tool)->NSRect {
        NSRect(x:bar.minX+6+CGFloat(t.rawValue)*38+(t.rawValue>7 ? 36:0),y:bar.minY+4,width:t == .ocr ? 74:38,height:36)
    }
    func hit(_ p:NSPoint)->Tool? {ready ? Tool.allCases.first{cell($0).contains(p)}:nil}
    func drawBar(){
        NSGraphicsContext.saveGraphicsState()
        let shadow=NSShadow();shadow.shadowBlurRadius=9;shadow.shadowColor=NSColor.black.withAlphaComponent(0.25);shadow.shadowOffset=NSSize(width:0,height:-2);shadow.set()
        rounded(bar,11,.white);NSGraphicsContext.restoreGraphicsState()
        for t in Tool.allCases{
            let r=cell(t)
            let on=t==active || t==hover
            if on || t == .ocr {rounded(r.insetBy(dx:1,dy:1),7,blue.withAlphaComponent(on ? 0.16:0.07))}
            let color:NSColor = t == .cancel ? ink : (on || [.ocr,.pin,.copy].contains(t)) ? blue : t == .undo && marks.isEmpty ? .lightGray : NSColor(white:0.24,alpha:1)
            let sym=NSImage(systemSymbolName:t.symbol,accessibilityDescription:t.tip)?.withSymbolConfiguration(.init(pointSize:16,weight:.medium))?.withSymbolConfiguration(.init(paletteColors:[color]))
            if let sym{sym.isTemplate=false;sym.draw(at:NSPoint(x:r.minX+19-sym.size.width/2,y:r.midY-sym.size.height/2),from:.zero,operation:.sourceOver,fraction:1)}
            if t == .ocr {drawText("识字",NSPoint(x:r.minX+34,y:r.midY-9),blue,.systemFont(ofSize:14,weight:.medium))}
        }
        if let hover{
            let x=clamp(cell(hover).midX-62,bar.minX,bar.maxX-124)
            let r=NSRect(x:x,y:bar.maxY+35<bounds.height ? bar.maxY+5:bar.minY-33,width:124,height:28)
            rounded(r,6,NSColor(white:0.1,alpha:0.94))
            let font=NSFont.systemFont(ofSize:13)
            let size=(hover.tip as NSString).size(withAttributes:[.font:font])
            drawText(hover.tip,NSPoint(x:r.midX-size.width/2,y:r.midY-size.height/2),.white,font)
        }
    }
    func paint(_ ctx:CGContext){
        ctx.saveGState();ctx.clip(to:selection);ctx.draw(cg,in:bounds)
        for m in marks{
            let r=spanRect(m.a,m.b)
            ctx.setStrokeColor(ink.cgColor);ctx.setLineWidth(2.6);ctx.setLineCap(.round);ctx.setLineJoin(.round)
            switch m.tool{
            case .box:ctx.stroke(r)
            case .oval:ctx.strokeEllipse(in:r)
            case .pen:ctx.addLines(between:m.path);ctx.strokePath()
            case .arrow:
                let angle=atan2(m.b.y-m.a.y,m.b.x-m.a.x)
                ctx.move(to:m.a);ctx.addLine(to:m.b)
                for t in [angle-0.5,angle+0.5] {ctx.move(to:m.b);ctx.addLine(to:NSPoint(x:m.b.x-14*cos(t),y:m.b.y-14*sin(t)))}
                ctx.strokePath()
            case .text:drawText(m.text,m.a,ink,annotationFont)
            case .mosaic:
                let src=NSRect(x:r.minX*sx,y:(bounds.height-r.maxY)*sy,width:r.width*sx,height:r.height*sy)
                let w=max(1,Int(r.width/10)),h=max(1,Int(r.height/10))
                if r.width>0 && r.height>0,let patch=cg.cropping(to:src),let tmp=bitmap(w,h){
                    tmp.draw(patch,in:NSRect(x:0,y:0,width:w,height:h))
                    if let tiny=tmp.makeImage(){ctx.saveGState();ctx.interpolationQuality = .none;ctx.draw(tiny,in:r);ctx.restoreGState()}
                }
            default:break
            }
        }
        ctx.restoreGState()
    }
    func bitmap(_ w:Int,_ h:Int)->CGContext?{
        CGContext(data:nil,width:w,height:h,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)
    }
    func result()->CGImage?{
        guard ready,let ctx=bitmap(Int((selection.width*sx).rounded()),Int((selection.height*sy).rounded())) else{return nil}
        ctx.scaleBy(x:sx,y:sy);ctx.translateBy(x:-selection.minX,y:-selection.minY)
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current=NSGraphicsContext(cgContext:ctx,flipped:false)
        paint(ctx)
        NSGraphicsContext.restoreGraphicsState()
        return ctx.makeImage()
    }
    override func draw(_ dirtyRect:NSRect){
        let ctx=NSGraphicsContext.current!.cgContext
        ctx.draw(cg,in:bounds);NSColor.black.withAlphaComponent(0.40).setFill();bounds.fill()
        guard ready else{return}
        paint(ctx)
        ctx.setStrokeColor(blue.cgColor);ctx.setLineWidth(2);ctx.stroke(selection)
        for pt in handles{
            let r=NSRect(x:pt.x-4,y:pt.y-4,width:8,height:8)
            ctx.setFillColor(blue.cgColor);ctx.fillEllipse(in:r);ctx.setStrokeColor(NSColor.white.cgColor);ctx.setLineWidth(1);ctx.strokeEllipse(in:r)
        }
        let x=min(selection.minX,bounds.maxX-135)
        let y=selection.maxY+35<bounds.height ? selection.maxY+8:selection.maxY-31
        let info=NSRect(x:x,y:y,width:130,height:25)
        rounded(info,5,NSColor(white:0.08,alpha:0.88))
        drawText("\(Int((selection.width*sx).rounded())) × \(Int((selection.height*sy).rounded()))",NSPoint(x:x+10,y:y+4),.white,.monospacedDigitSystemFont(ofSize:13,weight:.medium))
        if let field{let r=field.frame.insetBy(dx:-4,dy:-4);blue.setStroke();NSBezierPath(rect:r).stroke();rounded(NSRect(x:r.minX-11,y:r.minY,width:11,height:r.height),3,blue)}
        if idle{drawBar()}
    }
    func textIndex(_ p:NSPoint)->Int? {
        guard active==nil || active == .text else{return nil}
        return marks.lastIndex{$0.tool == .text && $0.textRect.insetBy(dx:-3,dy:-3).contains(p)}
    }
    override func mouseMoved(with e:NSEvent){
        let p=e.locationInWindow
        let t=hit(p)
        if t != hover {hover=t;needsDisplay=true}
        if ready && (bar.contains(p) || textIndex(p) != nil || (field?.frame.insetBy(dx:-16,dy:-5).contains(p) ?? false)){NSCursor.pointingHand.set()}
        else if ready && handle(p) != nil {NSCursor.openHand.set()}
        else if ready && selection.contains(p) && active==nil{NSCursor.openHand.set()}
        else{NSCursor.crosshair.set()}
    }
    func finishText(_ cancel:Bool=false){
        guard let f=field else{return}
        let value=f.stringValue;field=nil
        if !cancel && !value.isEmpty{marks.append(Mark(tool:.text,a:f.frame.origin,b:.zero,text:value))}
        f.removeFromSuperview();window?.makeFirstResponder(self);needsDisplay=true
    }
    func control(_ control:NSControl,textView:NSTextView,doCommandBy commandSelector:Selector)->Bool{
        if commandSelector == #selector(insertNewline(_:)) || commandSelector == #selector(cancelOperation(_:)){
            finishText(commandSelector == #selector(cancelOperation(_:)));return true
        }
        return false
    }
    override func mouseDown(with e:NSEvent){
        let p=e.locationInWindow;start=p;original=selection;hover=nil
        defer{needsDisplay=true}
        if let f=field,f.frame.insetBy(dx:-16,dy:-5).contains(p){original=f.frame;drag = .edit;return}
        finishText()
        if let t=hit(p){action(t);return}
        if ready,let i=handle(p){drag = .resize(i);return}
        if ready && selection.contains(p){
            if let i=textIndex(p){original=marks[i].textRect;drag = .text(i);return}
            guard let active else{drag = .move;return}
            if active == .text{
                let f=NSTextField()
                let x=clamp(p.x,selection.minX,selection.maxX-45),y=clamp(p.y-10,selection.minY,selection.maxY-23)
                f.frame=NSRect(x:x,y:y,width:min(330,selection.maxX-x),height:23)
                f.isBordered=false;f.drawsBackground=false;f.focusRingType = .none;f.font=annotationFont;f.textColor=ink;f.delegate=self
                f.cell?.isScrollable=true;field=f;addSubview(f);window?.makeFirstResponder(f)
            }else{
                marks.append(Mark(tool:active,a:p,b:p,path:[p]));drag = .drawing
            }
        }else{
            active=nil;marks.removeAll();selection = .zero;drag = .new
        }
    }
    override func mouseDragged(with e:NSEvent){
        let p=NSPoint(x:clamp(e.locationInWindow.x,0,bounds.maxX),y:clamp(e.locationInWindow.y,0,bounds.maxY))
        func moved(_ limit:NSRect)->NSPoint{
            NSPoint(x:clamp(original.minX+p.x-start.x,limit.minX,limit.maxX-original.width),y:clamp(original.minY+p.y-start.y,limit.minY,limit.maxY-original.height))
        }
        switch drag{
        case .new:selection=spanRect(start,p)
        case .move:selection.origin=moved(bounds)
        case .resize(let i):
            var a=original.origin,b=NSPoint(x:original.maxX,y:original.maxY)
            if [0,6,7].contains(i){a.x=min(p.x,b.x-3)}
            if [2,3,4].contains(i){b.x=max(p.x,a.x+3)}
            if [0,1,2].contains(i){a.y=min(p.y,b.y-3)}
            if [4,5,6].contains(i){b.y=max(p.y,a.y+3)}
            selection=spanRect(a,b)
        case .drawing:
            let i=marks.count-1;marks[i].b=p
            if marks[i].tool == .pen{marks[i].path.append(p)}
        case .text(let i):marks[i].a=moved(selection)
        case .edit:
            let pt=NSPoint(x:clamp(original.minX+p.x-start.x,selection.minX,selection.maxX-40),y:clamp(original.minY+p.y-start.y,selection.minY,selection.maxY-23))
            field?.frame=NSRect(origin:pt,size:NSSize(width:min(330,selection.maxX-pt.x),height:23))
        case .none:return
        }
        needsDisplay=true
    }
    override func mouseUp(with event:NSEvent){if !idle{mouseDragged(with:event);drag = .none;needsDisplay=true}}
    override func rightMouseDown(with event:NSEvent){app.dismiss()}
    override func performKeyEquivalent(with e:NSEvent)->Bool{
        if field==nil && ready && idle && e.modifierFlags.contains(.command){
            switch e.charactersIgnoringModifiers?.lowercased(){
            case "c":action(.copy)
            case "s":action(.save)
            case "z":action(.undo)
            default:return false
            }
            return true
        }
        return super.performKeyEquivalent(with:e)
    }
    override func keyDown(with e:NSEvent){
        if e.keyCode==53{app.dismiss();return}
        guard ready,idle else{return}
        switch e.charactersIgnoringModifiers?.lowercased(){
        case "o":action(.ocr)
        case "p":action(.pin)
        case "\r","\u{3}":action(.copy)
        default:break
        }
    }
    func action(_ t:Tool){
        defer{needsDisplay=true}
        if t == .cancel{app.dismiss();return}
        if t == .undo{_ = marks.popLast();return}
        if t.rawValue<Tool.undo.rawValue{active=active==t ? nil:t;return}
        guard let out=result(),let w=window else{NSSound.beep();return}
        let frame=w.convertToScreen(selection)
        switch t{
        case .copy:
            let p=NSPasteboard.general;p.clearContents()
            if p.writeObjects([NSImage(cgImage:out,size:selection.size)]){app.dismiss()}else{NSSound.beep()}
        case .pin:app.dismiss();app.pin(out,frame)
        case .ocr:app.dismiss(false);app.readers.append(Reader(out))
        case .save:app.dismiss(false);app.save(out)
        default:break
        }
    }
}
