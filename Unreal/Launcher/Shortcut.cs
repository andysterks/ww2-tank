using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;

namespace ForestPatrol
{
    internal static class Shortcut
    {
        [ComImport, Guid("00021401-0000-0000-C000-000000000046")]
        class ShellLink { }

        // IShellLinkW in vtable order. Only the four setters are used.
        [ComImport, Guid("000214F9-0000-0000-C000-000000000046"),
         InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        interface ILink
        {
            void GetPath(); void GetIDList(); void SetIDList(); void GetDescription();
            void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string value);
            void GetWorkingDirectory();
            void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string value);
            void GetArguments(); void SetArguments(); void GetHotkey(); void SetHotkey();
            void GetShowCmd(); void SetShowCmd(); void GetIconLocation();
            void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string value,int index);
            void SetRelativePath(); void Resolve();
            void SetPath([MarshalAs(UnmanagedType.LPWStr)] string value);
        }

        public static void Create(string root,string desktop,string source)
        {
            if (!Directory.Exists(desktop)) throw new DirectoryNotFoundException();
            string destination=Path.Combine(desktop,"Ardennes - Forest Patrol.lnk");
            if (File.Exists(destination)) throw new IOException("Shortcut already exists.");
            // Keep the launcher accessible if the original download is removed.
            // The link never targets a game folder that an update can retire.
            string copy=Path.Combine(root,"ForestPatrol-Launcher.exe");
            if (!File.Exists(copy)) File.Copy(source,copy,false);
            else if (!String.Equals(Path.GetFullPath(source),copy,StringComparison.OrdinalIgnoreCase))
                throw new IOException("Launcher already exists.");
            var link=(ILink)new ShellLink();
            try
            {
                link.SetPath(copy);
                link.SetWorkingDirectory(root);
                link.SetIconLocation(copy,0);
                link.SetDescription("Check for updates and play Forest Patrol");
                ((IPersistFile)link).Save(destination,false);
            }
            finally { Marshal.FinalReleaseComObject(link); }
        }
    }
}
