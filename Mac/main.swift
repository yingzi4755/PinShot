import Cocoa
import ScreenCaptureKit
import Carbon.HIToolbox
import ServiceManagement
import Vision
import UniformTypeIdentifiers

let blue = NSColor(calibratedRed:0.13,green:0.45,blue:0.96,alpha:1)
let ink = NSColor(calibratedRed:0.97,green:0.21,blue:0.19,alpha:1)
func alert(_ message:String, _ info:String = "", confirm:String? = nil) -> Bool {
    NSApp.activate(ignoringOtherApps:true)
    let a = NSAlert()
    a.messageText=message; a.informativeText=info
    a.addButton(withTitle:confirm ?? "好")
    if confirm != nil {a.addButton(withTitle:"取消")}
    return a.runModal() == .alertFirstButtonReturn
}
func copyText(_ s:String) {
    let p=NSPasteboard.general;p.clearContents();p.setString(s,forType:.string)
}
func drawText(_ s:String,_ point:NSPoint,_ color:NSColor,_ font:NSFont){
    (s as NSString).draw(at:point,withAttributes:[.font:font,.foregroundColor:color])
}
func rounded(_ r:NSRect,_ radius:CGFloat,_ color:NSColor){
    color.setFill();NSBezierPath(roundedRect:r,xRadius:radius,yRadius:radius).fill()
}
func imageData(_ image:CGImage,_ jpg:Bool)->Data?{
    NSBitmapImageRep(cgImage:image).representation(using: jpg ? .jpeg : .png,properties:jpg ? [.compressionFactor:0.94] : [:])
}

class CaptureWindow:NSWindow {
    override var canBecomeKey:Bool {true}
    override func cancelOperation(_ sender:Any?) {app.dismiss()}
}
final class PinPanel:NSPanel {
    override var canBecomeKey:Bool {false}
    override func mouseDown(with event:NSEvent){
        if event.clickCount>=2 {orderOut(nil);app.pins.removeAll{$0 === self}}
        else {orderFrontRegardless();performDrag(with:event)}
    }
}
final class PinView:NSImageView {
    override func acceptsFirstMouse(for event:NSEvent?)->Bool {true}
    override func mouseDown(with event:NSEvent){window?.mouseDown(with:event)}
}
func readImage(_ cg:CGImage)throws ->String {
    let request=VNRecognizeTextRequest()
    request.recognitionLevel = .accurate
    request.recognitionLanguages=["zh-Hans","en-US","zh-Hant"]
    request.usesLanguageCorrection=false
    request.minimumTextHeight=0.002
    // Leave room for punctuation touching the selection boundary.
    var source=cg
    let edge=24
    let zoom = cg.width<=1400 && cg.height<=800 ? 2 : 1
    if cg.width*cg.height<16000000,let ctx=CGContext(data:nil,width:cg.width*zoom+edge*2,height:cg.height*zoom+edge*2,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue){
        let r=CGRect(x:0,y:0,width:ctx.width,height:ctx.height)
        ctx.interpolationQuality = .none
        if let sample=cg.cropping(to:CGRect(x:0,y:0,width:1,height:1)){ctx.draw(sample,in:r)}
        ctx.interpolationQuality = .high
        ctx.draw(cg,in:CGRect(x:edge,y:edge,width:cg.width*zoom,height:cg.height*zoom))
        source=ctx.makeImage() ?? cg
    }
    try VNImageRequestHandler(cgImage:source,options:[:]).perform([request])
    return (request.results ?? []).compactMap{$0.topCandidates(1).first?.string}.joined(separator:"\n")
}
final class Reader:NSWindowController,NSWindowDelegate {
    let editor=NSTextView()
    let status=NSTextField(labelWithString:"正在本机识别…")
    let copyButton=NSButton(title:"复制全部",target:nil,action:nil)
    init(_ cg:CGImage){
        let panel=NSPanel(contentRect:NSRect(x:0,y:0,width:570,height:380),styleMask:[.titled,.closable,.resizable],backing:.buffered,defer:false)
        super.init(window:panel)
        panel.isReleasedWhenClosed=false;panel.title="PinShot · 提取文字";panel.level = .floating;panel.hidesOnDeactivate=false
        panel.delegate=self;panel.minSize=NSSize(width:370,height:220)
        let scroll=NSScrollView();scroll.hasVerticalScroller=true;scroll.borderType = .bezelBorder
        editor.isRichText=false;editor.font = .monospacedSystemFont(ofSize:15,weight:.regular)
        editor.isAutomaticQuoteSubstitutionEnabled=false;editor.isAutomaticDashSubstitutionEnabled=false
        editor.isAutomaticSpellingCorrectionEnabled=false;editor.isAutomaticTextReplacementEnabled=false
        editor.textContainerInset=NSSize(width:10,height:10);editor.isVerticallyResizable=true
        editor.autoresizingMask=[.width];editor.textContainer?.widthTracksTextView=true
        editor.maxSize=NSSize(width:CGFloat.greatestFiniteMagnitude,height:CGFloat.greatestFiniteMagnitude)
        scroll.documentView=editor;editor.isEditable=false
        copyButton.target=self;copyButton.action=#selector(copyAll);copyButton.isEnabled=false
        status.textColor = .secondaryLabelColor;status.lineBreakMode = .byTruncatingTail
        let v=panel.contentView!
        for child in [scroll,status,copyButton] as [NSView] {child.translatesAutoresizingMaskIntoConstraints=false;v.addSubview(child)}
        NSLayoutConstraint.activate([
            scroll.leadingAnchor.constraint(equalTo:v.leadingAnchor,constant:16),scroll.topAnchor.constraint(equalTo:v.topAnchor,constant:16),
            scroll.trailingAnchor.constraint(equalTo:v.trailingAnchor,constant:-16),scroll.bottomAnchor.constraint(equalTo:copyButton.topAnchor,constant:-14),
            copyButton.bottomAnchor.constraint(equalTo:v.bottomAnchor,constant:-14),copyButton.trailingAnchor.constraint(equalTo:v.trailingAnchor,constant:-16),
            status.leadingAnchor.constraint(equalTo:scroll.leadingAnchor),status.centerYAnchor.constraint(equalTo:copyButton.centerYAnchor),
            status.trailingAnchor.constraint(lessThanOrEqualTo:copyButton.leadingAnchor,constant:-8)])
        panel.center();NSApp.activate(ignoringOtherApps:true);panel.makeKeyAndOrderFront(nil)
        DispatchQueue.global(qos:.userInitiated).async { [weak self] in
            let result=Result{try readImage(cg)}
            DispatchQueue.main.async { [weak self] in
                guard let self else{return}
                switch result{
                case .success(let text):
                    self.editor.string=text;self.editor.isEditable=true
                    self.status.stringValue=text.isEmpty ? "未识别到文字，请重新框选" : "可编辑，或选中文字按 ⌘C"
                    self.copyButton.isEnabled = !text.isEmpty
                case .failure(let error):self.status.stringValue="识别失败："+error.localizedDescription
                }
            }
        }
    }
    @objc func copyAll(){copyText(editor.string);status.stringValue="已复制，可按 ⌘V 粘贴"}
    func windowWillClose(_ notification:Notification){app.readers.removeAll{$0 === self}}
    required init?(coder:NSCoder){fatalError()}
}

struct Shortcut {
    var code:UInt32=1
    var mods:UInt32=UInt32(controlKey|optionKey)
    static let letters:[UInt32:String]=[0:"A",1:"S",2:"D",3:"F",4:"H",5:"G",6:"Z",7:"X",8:"C",9:"V",11:"B",12:"Q",13:"W",14:"E",15:"R",16:"Y",17:"T",18:"1",19:"2",20:"3",21:"4",22:"6",23:"5",25:"9",26:"7",28:"8",29:"0",31:"O",32:"U",34:"I",35:"P",37:"L",38:"J",40:"K",45:"N",46:"M"]
    var name:String {
        var s=""
        for (flag,symbol) in [(controlKey,"⌃"),(optionKey,"⌥"),(shiftKey,"⇧"),(cmdKey,"⌘")] where mods & UInt32(flag) != 0 {s += symbol}
        return s+(Self.letters[code] ?? "?")
    }
}
// A denied request can return while macOS is still presenting its own dialog.
// Show recovery steps only on a later, user-initiated attempt.
struct CapturePermission {
    enum Decision { case capture, awaitSystem, explain }
    private var requested = false

    mutating func check(granted: Bool, request: () -> Bool) -> Decision {
        if granted {
            requested = false
            return .capture
        }
        if requested { return .explain }
        requested = true
        if request() {
            requested = false
            return .capture
        }
        return .awaitSystem
    }
}

final class App:NSObject,NSApplicationDelegate {
    var item:NSStatusItem!
    var hotKey:EventHotKeyRef?
    var key=Shortcut()
    var keyID:UInt32=1
    var captureWindow:CaptureWindow?
    var busy=false
    var permission = CapturePermission()
    var pins=[PinPanel]()
    var readers=[Reader]()
    var previous:NSRunningApplication?
    var savePanel:NSSavePanel?
    var recording=false
    func applicationDidFinishLaunching(_ notification:Notification){
        let root=NSMenu()
        let edit=NSMenu(title:"编辑")
        for (name,sel,k) in [("撤销","undo:","z"),("剪切","cut:","x"),("复制","copy:","c"),("粘贴","paste:","v"),("全选","selectAll:","a")]{
            edit.addItem(withTitle:name,action:NSSelectorFromString(sel),keyEquivalent:k)
        }
        let editRoot=NSMenuItem();editRoot.submenu=edit;root.addItem(editRoot);NSApp.mainMenu=root
        item=NSStatusBar.system.statusItem(withLength:NSStatusItem.squareLength)
        let button=item.button!
        let icon = NSApp.applicationIconImage!.copy() as! NSImage
        icon.size=NSSize(width:22,height:22)
        button.image=icon;button.setAccessibilityLabel("PinShot")
        button.target=self;button.action=#selector(click);button.sendAction(on:[.leftMouseUp,.rightMouseUp])
        var type=EventTypeSpec(eventClass:OSType(kEventClassKeyboard),eventKind:UInt32(kEventHotKeyPressed))
        InstallEventHandler(GetApplicationEventTarget(),{_,_,_ in
            DispatchQueue.main.async {app.trigger()}
            return noErr
        },1,&type,nil,nil)
        if let saved=UserDefaults.standard.array(forKey:"shortcut") as? [Int],saved.count==2{
            key=Shortcut(code:UInt32(saved[0]),mods:UInt32(saved[1]))
        }
        if !bind(key){_ = alert("快捷键 "+key.name+" 不可用","请右键点击菜单栏的取景框图标，更改截图快捷键。")}
    }
    func bind(_ value:Shortcut)->Bool{
        if hotKey != nil && value.name==key.name{return true}
        var next:EventHotKeyRef?
        let id=EventHotKeyID(signature:0x50534E50,id:keyID)
        guard RegisterEventHotKey(value.code,value.mods,id,GetApplicationEventTarget(),0,&next)==noErr else{return false}
        if let hotKey{UnregisterEventHotKey(hotKey)}
        keyID += 1;hotKey=next;key=value
        item?.button?.toolTip="PinShot  ·  "+key.name+" 截图，右键设置或退出"
        return true
    }
    @objc func click(){
        if NSApp.currentEvent?.type == .rightMouseUp || NSApp.currentEvent?.modifierFlags.contains(.control)==true {
            let menu=NSMenu()
            func add(_ title:String,_ action:Selector)->NSMenuItem{
                let i=menu.addItem(withTitle:title,action:action,keyEquivalent:"");i.target=self;return i
            }
            _=add("开始截图    "+key.name,#selector(now));_=add("3 秒后截图",#selector(later))
            menu.addItem(.separator());_=add("设置截图快捷键…",#selector(setKey))
            let login=add("登录时自动启动",#selector(toggleLogin))
            switch SMAppService.mainApp.status {case .enabled:login.state = .on;case .requiresApproval:login.state = .mixed;default:break}
            menu.addItem(.separator());_=add("退出 PinShot",#selector(quit))
            menu.popUp(positioning:nil,at:NSPoint(x:0,y:item.button!.bounds.minY-4),in:item.button!)
        }else{now()}
    }
    @objc func quit(){
        if pins.isEmpty && readers.isEmpty || alert("退出 PinShot？","所有贴图和识字窗口都会关闭。",confirm:"退出"){NSApp.terminate(nil)}
    }
    @objc func toggleLogin(){
        do{
            let service=SMAppService.mainApp
            if service.status == .enabled || service.status == .requiresApproval {try service.unregister()}
            else {
                try service.register()
                if service.status == .requiresApproval {SMAppService.openSystemSettingsLoginItems()}
            }
        }catch{_ = alert("无法更改登录项","请将 PinShot 放在应用程序文件夹后重试。"+error.localizedDescription)}
    }
    @objc func setKey(){
        guard !recording else{return}
        recording=true;defer{recording=false}
        NSApp.activate(ignoringOtherApps:true)
        let a=NSAlert();a.messageText="截图快捷键";a.informativeText="请按下组合键，包含 ⌃、⌥ 或 ⌘ 和一个字母或数字。"
        let label=NSTextField(labelWithString:key.name);label.font = .systemFont(ofSize:24,weight:.medium)
        label.alignment = .center;label.frame=NSRect(x:0,y:0,width:280,height:40);a.accessoryView=label
        a.addButton(withTitle:"保存");a.addButton(withTitle:"取消");a.addButton(withTitle:"恢复默认")
        var value=key
        let monitor=NSEvent.addLocalMonitorForEvents(matching:.keyDown){e in
            guard let _=Shortcut.letters[UInt32(e.keyCode)] else{return e}
            var mods:UInt32=0
            if e.modifierFlags.contains(.control){mods |= UInt32(controlKey)}
            if e.modifierFlags.contains(.option){mods |= UInt32(optionKey)}
            if e.modifierFlags.contains(.command){mods |= UInt32(cmdKey)}
            guard mods != 0 else{return nil}
            if e.modifierFlags.contains(.shift){mods |= UInt32(shiftKey)}
            value=Shortcut(code:UInt32(e.keyCode),mods:mods);label.stringValue=value.name;return nil
        }
        let result=a.runModal();if let monitor{NSEvent.removeMonitor(monitor)}
        if result == .alertThirdButtonReturn{value=Shortcut()}else if result != .alertFirstButtonReturn{return}
        if bind(value){UserDefaults.standard.set([Int(value.code),Int(value.mods)],forKey:"shortcut")}
        else{_ = alert("该组合键已占用","请换一个快捷键。原设置已保留。")}
    }
    @objc func now(){trigger(0.18)}
    @objc func later(){trigger(3)}
    func trigger(_ delay:Double=0){
        guard !busy,!recording,captureWindow==nil,savePanel==nil,NSApp.modalWindow==nil else{return}
        busy=true
        DispatchQueue.main.asyncAfter(deadline:.now()+delay){[self] in
            previous=NSWorkspace.shared.frontmostApplication
            switch permission.check(granted: CGPreflightScreenCaptureAccess(), request: CGRequestScreenCaptureAccess) {
            case .capture:
                break
            case .awaitSystem:
                busy = false
                return
            case .explain:
                defer { busy = false }
                let help = "请允许 PinShot 录制屏幕，退出后重新打开。若升级后开关已开仍反复提示，请用“−”移除旧条目，再点“＋”添加当前应用。\n\n当前应用：\(Bundle.main.bundlePath)"
                if alert("请检查屏幕录制权限", help, confirm: "打开系统设置") {
                    NSWorkspace.shared.open(URL(string:"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture")!)
                }
                return
            }
            guard let screen=NSScreen.screens.first(where:{$0.frame.contains(NSEvent.mouseLocation)}) ?? NSScreen.main,
                  let id=screen.deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as? UInt32 else{busy=false;return}
            Task { @MainActor in
                defer{busy=false}
                do{
                    let content=try await SCShareableContent.excludingDesktopWindows(false,onScreenWindowsOnly:true)
                    guard let display=content.displays.first(where:{$0.displayID==id}) else{throw CocoaError(.fileReadUnknown)}
                    let filter=SCContentFilter(display:display,excludingWindows:[])
                    let config=SCStreamConfiguration()
                    config.width=Int(screen.frame.width*screen.backingScaleFactor);config.height=Int(screen.frame.height*screen.backingScaleFactor)
                    config.showsCursor=false
                    let cg=try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
                    displayCapture(cg,screen)
                }catch{_ = alert("截图失败",error.localizedDescription)}
            }
        }
    }
    func displayCapture(_ cg:CGImage,_ screen:NSScreen){
        let w=CaptureWindow(contentRect:screen.frame,styleMask:.borderless,backing:.buffered,defer:false)
        w.setFrame(screen.frame,display:false)
        w.level = .screenSaver;w.collectionBehavior=[.canJoinAllSpaces,.fullScreenAuxiliary];w.isReleasedWhenClosed=false
        let canvas=Canvas(cg,screen.frame.size)
        w.contentView=canvas;captureWindow=w;w.acceptsMouseMovedEvents=true
        NSApp.activate(ignoringOtherApps:true);w.makeKeyAndOrderFront(nil);w.makeFirstResponder(canvas)
    }
    func dismiss(_ restore:Bool=true){
        captureWindow?.orderOut(nil);captureWindow=nil
        if restore,let previous,previous.processIdentifier != ProcessInfo.processInfo.processIdentifier{previous.activate(options:[])}
    }
    func pin(_ image:CGImage,_ rect:NSRect){
        let p=PinPanel(contentRect:rect,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
        p.level = .floating;p.isFloatingPanel=true;p.hidesOnDeactivate=false;p.isReleasedWhenClosed=false
        p.collectionBehavior=[.canJoinAllSpaces,.fullScreenAuxiliary];p.hasShadow=true
        let v=PinView(frame:NSRect(origin:.zero,size:rect.size))
        v.image=NSImage(cgImage:image,size:rect.size);v.wantsLayer=true;v.layer?.borderWidth=1;v.layer?.borderColor=blue.cgColor
        p.contentView=v;p.setFrame(rect,display:true);pins.append(p);p.orderFrontRegardless()
    }
    @objc func formatChange(_ sender:NSPopUpButton){
        guard let panel=savePanel else{return}
        let jpg=sender.indexOfSelectedItem==1
        panel.allowedContentTypes=jpg ? [.jpeg] : [.png]
        let base=(panel.nameFieldStringValue as NSString).deletingPathExtension
        panel.nameFieldStringValue=base+(jpg ? ".jpg" : ".png")
    }
    func save(_ cg:CGImage){
        let panel=NSSavePanel();savePanel=panel;defer{savePanel=nil}
        let date=DateFormatter();date.dateFormat="yyyyMMdd_HHmmss"
        panel.nameFieldStringValue="PinShot_"+date.string(from:Date())+".png"
        panel.allowedContentTypes=[.png];panel.isExtensionHidden=false
        let choice=NSPopUpButton(frame:NSRect(x:0,y:0,width:215,height:30))
        choice.addItems(withTitles:["PNG · 无损","JPG · 高质量"]);choice.target=self;choice.action=#selector(formatChange(_:))
        panel.accessoryView=choice
        if panel.runModal() == .OK,let url=panel.url{
            do{guard let data=imageData(cg,choice.indexOfSelectedItem==1) else{throw CocoaError(.fileWriteUnknown)}
                try data.write(to:url,options:.atomic)
            }catch{_ = alert("保存失败",error.localizedDescription)}
        }
    }
}
let app=App()
let application=NSApplication.shared
application.setActivationPolicy(.accessory)
application.delegate=app
#if DEMO
try renderDemo()

#elseif TESTING
runTests()
#else
application.run()
#endif
