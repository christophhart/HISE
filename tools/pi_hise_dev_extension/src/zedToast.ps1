# Executed by Windows PowerShell. A folder URI can create another Zed window;
# only activate a live window belonging to the process we identified instead.
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class ZedWindow {
    delegate bool Visitor(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Visitor visitor, IntPtr data);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out int pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    static extern int GetWindowText(IntPtr hwnd, StringBuilder title, int size);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool ShowWindowAsync(IntPtr hwnd, int command);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hwnd);

    static int ProcessId(IntPtr hwnd) {
        int id;
        GetWindowThreadProcessId(hwnd, out id);
        return id;
    }
    public static long Find(int pid, string folder, bool remote) {
        IntPtr single = IntPtr.Zero, match = IntPtr.Zero;
        int count = 0, matches = 0;
        EnumWindows(delegate(IntPtr hwnd, IntPtr data) {
            if (!IsWindowVisible(hwnd) || ProcessId(hwnd) != pid) return true;
            var title = new StringBuilder(1024);
            if (GetWindowText(hwnd, title, title.Capacity) == 0) return true;
            single = hwnd;
            count++;
            var text = title.ToString();
            // Do not match the local folder inside a remote "HOST - folder" title.
            if (text.Equals(folder, StringComparison.OrdinalIgnoreCase)
                    || text.StartsWith(folder + " - ", StringComparison.OrdinalIgnoreCase)) {
                matches++;
                match = hwnd;
                if (!remote && hwnd == GetForegroundWindow()) { matches = 1; return false; }
            }
            return true;
        }, IntPtr.Zero);
        return (matches == 1 ? match : !remote && count == 1 ? single : IntPtr.Zero).ToInt64();
    }
    public static IntPtr Target;
    public static int Owner;
    public static ManualResetEvent Clicked = new ManualResetEvent(false);
    public static void Activate(object sender, object args) {
        if (ProcessId(Target) == Owner) {
            if (IsIconic(Target)) ShowWindowAsync(Target, 9); // SW_RESTORE
            SetForegroundWindow(Target);
        }
        Clicked.Set();
    }
}
'@

if ($env:HISE_TOAST_REMOTE) {
    # The receiver need not run inside Zed. Never fall back to the receiver's own window.
    $session = [Diagnostics.Process]::GetCurrentProcess().SessionId
    $editors = @(Get-Process -Name Zed -ErrorAction SilentlyContinue | Where-Object {
        $_.SessionId -eq $session -and $_.MainWindowHandle -ne 0
    })
    if ($editors.Count -eq 1) {
        [ZedWindow]::Owner = $editors[0].Id
        $title = "$env:HISE_TOAST_REMOTE - $env:HISE_TOAST_FOLDER"
        [ZedWindow]::Target = [IntPtr][ZedWindow]::Find($editors[0].Id, $title, $true)
    }
} else {
    $parent = $PID
    for ($i = 0; $i -lt 12 -and $parent; $i++) {
        $process = Get-CimInstance Win32_Process -Filter "ProcessId=$parent" -ErrorAction SilentlyContinue
        if ($process.Name -eq 'Zed.exe') {
            [ZedWindow]::Owner = $parent
            [ZedWindow]::Target = [IntPtr][ZedWindow]::Find($parent, $env:HISE_TOAST_FOLDER, $false)
            break
        }
        $parent = $process.ParentProcessId
    }
}

[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null
[Windows.UI.Notifications.ToastNotification, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null
[Windows.Data.Xml.Dom.XmlDocument, Windows.Data.Xml.Dom.XmlDocument, ContentType = WindowsRuntime] > $null
$xml = New-Object Windows.Data.Xml.Dom.XmlDocument
$action = if ([ZedWindow]::Target -ne [IntPtr]::Zero) {
    '<actions><action content="Focus Zed" arguments="focus" activationType="foreground"/></actions>'
} else { '' }
$xml.LoadXml(@"
<toast>
    <visual><binding template="ToastGeneric"><text/><text/><text/></binding></visual>
    $action
    <audio src="ms-winsoundevent:Notification.Mail"/>
</toast>
"@)
$nodes = $xml.GetElementsByTagName('text')
$lines = ConvertFrom-Json -InputObject $env:HISE_TOAST_LINES
for ($i = 0; $i -lt 3; $i++) {
    $null = $nodes.Item($i).AppendChild($xml.CreateTextNode($lines[$i]))
}
$id = '{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\WindowsPowerShell\v1.0\powershell.exe'
$notifier = [Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier($id)
$toast = [Windows.UI.Notifications.ToastNotification]::new($xml)
if ([ZedWindow]::Target -ne [IntPtr]::Zero) {
    # PowerShell cannot subscribe to WinRT events with Register-ObjectEvent.
    # Use a CLR callback: the activation thread has no PowerShell runspace.
    $add = $toast.GetType().GetMethod('add_Activated')
    $callback = [Delegate]::CreateDelegate($add.GetParameters()[0].ParameterType, [ZedWindow].GetMethod('Activate'))
    $token = $add.Invoke($toast, @($callback))
}
$notifier.Show($toast)
if ($callback) {
    $null = [ZedWindow]::Clicked.WaitOne(120000)
    [GC]::KeepAlive($toast)
}
