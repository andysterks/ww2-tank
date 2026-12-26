using System;
using System.IO;
using System.Net;
using System.Threading;

namespace ForestPatrol
{
    // Exercise the launcher's actual HTTPS, signature and upgrade paths in an
    // isolated test installation. No user shortcuts or live game files.
    internal static class CheckPublished
    {
        public static int Main(string[] args)
        {
            try
            {
                ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
                string path=Path.GetFullPath(args[0]);
                var store=new Store(path,Release.Resource("Release.pub"));
                var token=CancellationToken.None;
                Release check=GitHub.Check(token);
                if (check.Number.ToString()!=args[1]) throw new InvalidDataException("Unexpected latest version " + check.Number);
                Installed prior=store.Best();
                Console.WriteLine("Installed {0}. Latest {1}.",prior==null ? "none" : prior.Build.Number.ToString(),check.Number);
                if (store.Needed(check))
                {
                    var updated=GitHub.Read(check.Url,token,
                        input=>store.Install(check,input,(n,size)=>{},token,()=>false));
                    if (prior!=null && store.Load(true).DirectoryName!=prior.DirectoryName)
                        throw new InvalidDataException("Previous installation was lost.");
                    Console.WriteLine("Verified and installed {0} bytes. SHA-256 {1}",updated.Build.Length,updated.Build.Digest);
                }
                var installed=store.Best();
                if (!installed.Complete() || store.Needed(GitHub.Check(token)))
                    throw new InvalidDataException("Second check failed.");
                Console.WriteLine("PASS   Launch again with no download. " + installed.Executable);
                return 0;
            }
            catch (Exception error) { Console.Error.WriteLine(error); return 1; }
        }
    }
}
