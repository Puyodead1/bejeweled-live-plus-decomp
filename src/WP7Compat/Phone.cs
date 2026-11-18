// Desktop stand-ins for Microsoft.Phone.Shell / Microsoft.Phone.Tasks.
using System;
using System.Diagnostics;

namespace Microsoft.Phone.Shell
{
    public class ActivatedEventArgs : EventArgs { public bool IsApplicationInstancePreserved => true; }
    public class DeactivatedEventArgs : EventArgs { }

    /// <summary>Phone app lifecycle service. Desktop apps are never tombstoned, so these events never fire.</summary>
    public sealed class PhoneApplicationService
    {
        public static PhoneApplicationService Current { get; } = new PhoneApplicationService();
        public event EventHandler<ActivatedEventArgs> Activated { add { } remove { } }
        public event EventHandler<DeactivatedEventArgs> Deactivated { add { } remove { } }
    }
}

namespace Microsoft.Phone.Tasks
{
    public enum MarketplaceContentType { Applications = 1, Music = 2 }

    public sealed class MarketplaceDetailTask
    {
        public string ContentIdentifier { get; set; }
        public MarketplaceContentType ContentType { get; set; }
        public void Show() { } // The WP7 Marketplace no longer exists.
    }

    public sealed class WebBrowserTask
    {
        public Uri Uri { get; set; }

        public void Show()
        {
            if (Uri == null) return;
            try { Process.Start(new ProcessStartInfo(Uri.ToString()) { UseShellExecute = true }); }
            catch (Exception) { }
        }
    }
}
