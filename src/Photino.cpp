#include "Photino.h"

#include <dlfcn.h>

#include <iostream>
#include <stdexcept>

namespace {

using CtorFn = void* (*)(void* /*PhotinoWindow::NativeParameters*/);
using DtorFn = void (*)(void*);
using SetTitleFn = void (*)(void*, const char*);
using SetMaximizedFn = void (*)(void*, bool);
using NavigateToUrlFn = void (*)(void*, const char*);
using SendWebMessageFn = void (*)(void*, const char*);
using WaitForExitFn = void (*)(void*);
using CloseFn = void (*)(void*);

struct Api {
    void* lib = nullptr;
    CtorFn ctor = nullptr;
    DtorFn dtor = nullptr;
    SetTitleFn setTitle = nullptr;
    SetMaximizedFn setMaximized = nullptr;
    NavigateToUrlFn navigateToUrl = nullptr;
    SendWebMessageFn sendWebMessage = nullptr;
    WaitForExitFn waitForExit = nullptr;
    CloseFn close = nullptr;

    Api() {
        lib = dlopen("Photino.Native.so", RTLD_NOW | RTLD_LOCAL);
        if (!lib) {
            throw std::runtime_error(std::string("Failed to load Photino.Native.so: ") + dlerror());
        }
        ctor = reinterpret_cast<CtorFn>(dlsym(lib, "Photino_ctor"));
        dtor = reinterpret_cast<DtorFn>(dlsym(lib, "Photino_dtor"));
        setTitle = reinterpret_cast<SetTitleFn>(dlsym(lib, "Photino_SetTitle"));
        setMaximized = reinterpret_cast<SetMaximizedFn>(dlsym(lib, "Photino_SetMaximized"));
        navigateToUrl = reinterpret_cast<NavigateToUrlFn>(dlsym(lib, "Photino_NavigateToUrl"));
        sendWebMessage = reinterpret_cast<SendWebMessageFn>(dlsym(lib, "Photino_SendWebMessage"));
        waitForExit = reinterpret_cast<WaitForExitFn>(dlsym(lib, "Photino_WaitForExit"));
        close = reinterpret_cast<CloseFn>(dlsym(lib, "Photino_Close"));

        if (!ctor || !dtor || !setTitle || !setMaximized || !navigateToUrl || !sendWebMessage || !waitForExit || !close) {
            throw std::runtime_error("Failed to resolve Photino.Native symbols");
        }
    }
};

Api& api() {
    static Api a;
    return a;
}

} // namespace

PhotinoWindow::Slot PhotinoWindow::slots_[2];

PhotinoWindow::PhotinoWindow(const Options& options) {
    // Assign a callback slot.
    if (slots_[0].window == nullptr) {
        slot_ = &slots_[0];
        slot_->webMessage = &PhotinoWindow::webMessage0;
        slot_->closing = &PhotinoWindow::closing0;
    } else if (slots_[1].window == nullptr) {
        slot_ = &slots_[1];
        slot_->webMessage = &PhotinoWindow::webMessage1;
        slot_->closing = &PhotinoWindow::closing1;
    } else {
        throw std::runtime_error("PhotinoWindow: no free callback slot (max 2 windows supported)");
    }
    slot_->window = this;

    NativeParameters p{};
    p.StartUrl = options.startUrl.empty() ? nullptr : options.startUrl.c_str();
    p.Title = options.title.empty() ? nullptr : options.title.c_str();
    p.WindowIconFile = options.iconFile.empty() ? nullptr : options.iconFile.c_str();
    p.NativeParent = options.parent ? options.parent->nativeHandle() : nullptr;
    p.ClosingHandler = slot_->closing;
    p.WebMessageReceivedHandler = slot_->webMessage;
    p.Left = options.left;
    p.Top = options.top;
    p.Width = options.width;
    p.Height = options.height;
    p.Zoom = 100;
    p.MinWidth = options.minWidth;
    p.MinHeight = options.minHeight;
    p.MaxWidth = 0;
    p.MaxHeight = 0;
    p.CenterOnInitialize = options.centerOnInitialize ? 1 : 0;
    p.Chromeless = options.chromeless ? 1 : 0;
    p.Transparent = options.transparent ? 1 : 0;
    p.ContextMenuEnabled = options.contextMenuEnabled ? 1 : 0;
    p.DevToolsEnabled = options.devToolsEnabled ? 1 : 0;
    p.FullScreen = options.fullScreen ? 1 : 0;
    p.Maximized = options.maximized ? 1 : 0;
    p.Minimized = false;
    p.Resizable = options.resizable ? 1 : 0;
    p.Topmost = options.topmost ? 1 : 0;
    p.UseOsDefaultLocation = options.useOsDefaultLocation ? 1 : 0;
    p.UseOsDefaultSize = options.useOsDefaultSize ? 1 : 0;
    p.GrantBrowserPermissions = options.grantBrowserPermissions ? 1 : 0;
    p.MediaAutoplayEnabled = options.mediaAutoplayEnabled ? 1 : 0;
    p.FileSystemAccessEnabled = options.fileSystemAccessEnabled ? 1 : 0;
    p.WebSecurityEnabled = options.webSecurityEnabled ? 1 : 0;
    p.JavascriptClipboardAccessEnabled = options.javascriptClipboardAccessEnabled ? 1 : 0;
    p.MediaStreamEnabled = options.mediaStreamEnabled ? 1 : 0;
    p.SmoothScrollingEnabled = options.smoothScrollingEnabled ? 1 : 0;
    p.IgnoreCertificateErrorsEnabled = options.ignoreCertificateErrorsEnabled ? 1 : 0;
    p.NotificationsEnabled = options.notificationsEnabled ? 1 : 0;
    p.Size = static_cast<int32_t>(sizeof(NativeParameters));

    handle_ = api().ctor(&p);
    if (!handle_) {
        slot_->window = nullptr;
        slot_ = nullptr;
        throw std::runtime_error("Photino_ctor returned null");
    }
}

PhotinoWindow::~PhotinoWindow() {
    // We don't own the native window lifetime after WaitForExit/close semantics are unclear.
    // Photino_dtor exists but calling it while message loop is active can be unsafe.
    // For Step 1 (process-lifetime windows) we leak the native handle on destruction.
    if (slot_) {
        slot_->window = nullptr;
        slot_->webMessage = nullptr;
        slot_->closing = nullptr;
        slot_ = nullptr;
    }
    handle_ = nullptr;
}

void PhotinoWindow::setTitle(const std::string& title) {
    if (handle_) api().setTitle(handle_, title.c_str());
}

void PhotinoWindow::setMaximized(bool maximized) {
    if (handle_) api().setMaximized(handle_, maximized);
}

void PhotinoWindow::load(const std::string& url) {
    if (handle_) api().navigateToUrl(handle_, url.c_str());
}

void PhotinoWindow::sendWebMessage(const std::string& message) {
    if (handle_) api().sendWebMessage(handle_, message.c_str());
}

void PhotinoWindow::close() {
    if (handle_) api().close(handle_);
}

void PhotinoWindow::waitForClose() {
    if (handle_) api().waitForExit(handle_);
}

void PhotinoWindow::setWebMessageHandler(std::function<void(std::string)> handler) {
    webMessageHandler_ = std::move(handler);
}

void PhotinoWindow::setClosingHandler(std::function<bool()> handler) {
    closingHandler_ = std::move(handler);
}

void PhotinoWindow::webMessage0(const char* msg) {
    auto* w = slots_[0].window;
    if (w && w->webMessageHandler_) w->webMessageHandler_(msg ? std::string(msg) : std::string());
}

void PhotinoWindow::webMessage1(const char* msg) {
    auto* w = slots_[1].window;
    if (w && w->webMessageHandler_) w->webMessageHandler_(msg ? std::string(msg) : std::string());
}

uint8_t PhotinoWindow::closing0() {
    auto* w = slots_[0].window;
    if (w && w->closingHandler_) return w->closingHandler_() ? 1 : 0;
    return 1;
}

uint8_t PhotinoWindow::closing1() {
    auto* w = slots_[1].window;
    if (w && w->closingHandler_) return w->closingHandler_() ? 1 : 0;
    return 1;
}
