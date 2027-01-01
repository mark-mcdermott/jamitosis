#import <AppKit/AppKit.h>
#import <ServiceManagement/ServiceManagement.h>
#include <juce_core/juce_core.h>

namespace jam {
void setDockPresence (bool show)
{
    const auto policy = show ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory;
    if (NSApp.activationPolicy != policy) [NSApp setActivationPolicy:policy];
}

bool loginEnabled()
{
    if (@available(macOS 13.0, *))
        return SMAppService.mainAppService.status == SMAppServiceStatusEnabled;
    return false;
}

juce::String setLogin (bool enabled)
{
    if (@available(macOS 13.0, *))
    {
        auto* service = SMAppService.mainAppService;
        NSError* error = nil;
        if (enabled && service.status == SMAppServiceStatusRequiresApproval)
        {
            [SMAppService openSystemSettingsLoginItems];
            return "Enable Jamitosis in System Settings > Login Items.";
        }
        BOOL ok = enabled ? [service registerAndReturnError:&error]
                          : [service unregisterAndReturnError:&error];
        if (! ok) return juce::String::fromUTF8 (error.localizedDescription.UTF8String);
        if (enabled && ! loginEnabled()) return "Check Jamitosis in System Settings > Login Items.";
        return {};
    }
    return "Launch at login requires macOS 13 or newer.";
}
}
