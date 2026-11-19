// Microsoft.Phone.Shell / Microsoft.Phone.Tasks stand-ins. The app is never tombstoned, so the lifecycle events never
// fire; the WP7 Marketplace no longer exists; WebBrowserTask opens the system browser where SDL can.
// Included by cpp/generated/stubs/stubs.h (see tools/cs2cpp/provided.json).
#pragma once
#include "cs/Lang.h"
#include "bcl/System.h"

namespace Microsoft::Phone::Shell {

class ActivatedEventArgs : public ::System::EventArgs
{
public:
    ActivatedEventArgs() {}
};

class DeactivatedEventArgs : public ::System::EventArgs
{
public:
    DeactivatedEventArgs() {}
};

class PhoneApplicationService : public virtual ::cs::Object
{
public:
    PhoneApplicationService() {}
    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<ActivatedEventArgs>)>> Activated{};
    ::cs::Ref<::cs::Delegate<void(::cs::Ref<::cs::Object>, ::cs::Ref<DeactivatedEventArgs>)>> Deactivated{};
    static ::cs::Ref<PhoneApplicationService> Current()
    {
        static ::cs::Ref<PhoneApplicationService> current = ::cs::New<PhoneApplicationService>();
        return current;
    }
};

}  // namespace Microsoft::Phone::Shell

namespace Microsoft::Phone::Tasks {

class MarketplaceDetailTask : public virtual ::cs::Object
{
public:
    MarketplaceDetailTask() {}
    MarketplaceContentType ContentType() { return type_; }
    void SetContentType(MarketplaceContentType v) { type_ = v; }
    void Show() {}

private:
    MarketplaceContentType type_{};
};

class WebBrowserTask : public virtual ::cs::Object
{
public:
    WebBrowserTask() {}
    void Show();
    ::cs::Ref<::System::Uri> Uri() { return uri_; }
    void SetUri(const ::cs::Ref<::System::Uri>& v) { uri_ = v; }

private:
    ::cs::Ref<::System::Uri> uri_;
};

}  // namespace Microsoft::Phone::Tasks
