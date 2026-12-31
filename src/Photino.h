#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

// Minimal C++ wrapper around Photino.Native (Linux) for the FuturesTrading port.
// Only what Step 1 needs. Callbacks have no user-context in Photino.Native, so we
// route via fixed slots (enough for futures + options windows).
class PhotinoWindow {
public:
    struct Options {
        std::string title;
        std::string startUrl;
        std::string iconFile;
        int width = 1280;
        int height = 800;
        int minWidth = 800;
        int minHeight = 600;
        int left = 0;
        int top = 0;
        bool centerOnInitialize = false;
        bool useOsDefaultSize = false;
        bool useOsDefaultLocation = false;
        bool maximized = false;
        bool resizable = true;
        bool topmost = false;
        bool contextMenuEnabled = true;
        bool devToolsEnabled = true;
        bool chromeless = false;
        bool transparent = false;
        bool fullScreen = false;
        bool grantBrowserPermissions = true;
        bool mediaAutoplayEnabled = false;
        bool fileSystemAccessEnabled = false;
        bool webSecurityEnabled = true;
        bool javascriptClipboardAccessEnabled = true;
        bool mediaStreamEnabled = true;
        bool smoothScrollingEnabled = true;
        bool ignoreCertificateErrorsEnabled = false;
        bool notificationsEnabled = false;
        PhotinoWindow* parent = nullptr;
    };

    explicit PhotinoWindow(const Options& options);
    ~PhotinoWindow();

    PhotinoWindow(const PhotinoWindow&) = delete;
    PhotinoWindow& operator=(const PhotinoWindow&) = delete;

    void setTitle(const std::string& title);
    void setMaximized(bool maximized);
    void load(const std::string& url);
    void sendWebMessage(const std::string& message);
    void close();
    void waitForClose();

    void setWebMessageHandler(std::function<void(std::string)> handler);
    // Return true to allow close, false to cancel.
    void setClosingHandler(std::function<bool()> handler);

    void* nativeHandle() const { return handle_; }

private:
    struct NativeParameters {
        const char* StartString = nullptr;
        const char* StartUrl = nullptr;
        const char* Title = nullptr;
        const char* WindowIconFile = nullptr;
        const char* TemporaryFilesPath = nullptr;
        const char* UserAgent = nullptr;
        const char* BrowserControlInitParameters = nullptr;
        const char* NotificationRegistrationId = nullptr;
        void* NativeParent = nullptr;
        uint8_t (*ClosingHandler)() = nullptr;
        void (*FocusInHandler)() = nullptr;
        void (*FocusOutHandler)() = nullptr;
        void (*ResizedHandler)(int, int) = nullptr;
        void (*MaximizedHandler)() = nullptr;
        void (*RestoredHandler)() = nullptr;
        void (*MinimizedHandler)() = nullptr;
        void (*MovedHandler)(int, int) = nullptr;
        void (*WebMessageReceivedHandler)(const char*) = nullptr;
        const char* CustomSchemeNames[16] = {};
        void* CustomSchemeHandler = nullptr;
        int32_t Left = 0;
        int32_t Top = 0;
        int32_t Width = 0;
        int32_t Height = 0;
        int32_t Zoom = 100;
        int32_t MinWidth = 0;
        int32_t MinHeight = 0;
        int32_t MaxWidth = 0;
        int32_t MaxHeight = 0;
        uint8_t CenterOnInitialize = 0;
        uint8_t Chromeless = 0;
        uint8_t Transparent = 0;
        uint8_t ContextMenuEnabled = 1;
        uint8_t DevToolsEnabled = 1;
        uint8_t FullScreen = 0;
        uint8_t Maximized = 0;
        uint8_t Minimized = 0;
        uint8_t Resizable = 1;
        uint8_t Topmost = 0;
        uint8_t UseOsDefaultLocation = 0;
        uint8_t UseOsDefaultSize = 0;
        uint8_t GrantBrowserPermissions = 1;
        uint8_t MediaAutoplayEnabled = 0;
        uint8_t FileSystemAccessEnabled = 0;
        uint8_t WebSecurityEnabled = 1;
        uint8_t JavascriptClipboardAccessEnabled = 1;
        uint8_t MediaStreamEnabled = 1;
        uint8_t SmoothScrollingEnabled = 1;
        uint8_t IgnoreCertificateErrorsEnabled = 0;
        uint8_t NotificationsEnabled = 0;
        uint8_t _pad[3] = {};
        int32_t Size = static_cast<int32_t>(sizeof(NativeParameters));
    };
    static_assert(sizeof(NativeParameters) == 344, "PhotinoNativeParameters size mismatch");
    static_assert(offsetof(NativeParameters, WebMessageReceivedHandler) == 136, "offset mismatch");
    static_assert(offsetof(NativeParameters, CustomSchemeHandler) == 272, "offset mismatch");
    static_assert(offsetof(NativeParameters, Left) == 280, "offset mismatch");

    struct Slot {
        PhotinoWindow* window = nullptr;
        void (*webMessage)(const char*) = nullptr;
        uint8_t (*closing)() = nullptr;
    };

    static void webMessage0(const char* msg);
    static void webMessage1(const char* msg);
    static uint8_t closing0();
    static uint8_t closing1();

    Slot* slot_ = nullptr;
    void* handle_ = nullptr;
    std::function<void(std::string)> webMessageHandler_;
    std::function<bool()> closingHandler_;

    static Slot slots_[2];
};
