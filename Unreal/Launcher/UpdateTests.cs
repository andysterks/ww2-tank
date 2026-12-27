using System;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

namespace ForestPatrol
{
    internal static class UpdateTests
    {
        static void Check(bool pass,string description)
        {
            if (!pass) throw new Exception(description);
            Console.WriteLine("PASS   " + description);
        }
        static void Reject(Action run, string what)
        {
            try { run(); }
            catch (InvalidDataException) { Check(true,what); return; }
            catch (IOException) { Check(true,what); return; }
            catch (OperationCanceledException) { Check(true,what); return; }
            throw new Exception("Unexpected success for " + what);
        }
        static byte[] Payload(string extra, bool complete)
        {
            using (var stream = new MemoryStream())
            {
                using (var zip = new ZipArchive(stream,ZipArchiveMode.Create,true))
                {
                    foreach (var file in new [] { "Windows/Playtest.txt", "Windows/ForestPatrol.exe",
                        "Windows/ForestPatrol/Binaries/Win64/ForestPatrol-Win64-Shipping.exe",
                        "Windows/ForestPatrol/Content/Paks/ForestPatrol-Windows.pak",
                        "Windows/ForestPatrol/Content/Paks/ForestPatrol-Windows.utoc",
                        complete ? "Windows/ForestPatrol/Content/Paks/ForestPatrol-Windows.ucas" : null, extra })
                        if (file != null)
                            using (var entry = zip.CreateEntry(file).Open()) entry.WriteByte(1);
                }
                return stream.ToArray();
            }
        }
        static Release Sign(RSACryptoServiceProvider key,string version,byte[] data)
        {
            using (var hash = SHA256.Create())
            {
                string body = "ForestPatrol/Windows/1\n" + version + "\n" + data.Length + "\n" +
                    BitConverter.ToString(hash.ComputeHash(data)).Replace("-","") + "\n";
                var signature = key.SignData(Encoding.ASCII.GetBytes(body),CryptoConfig.MapNameToOID("SHA256"));
                return new Release(body + Convert.ToBase64String(signature) + "\n",key.ToXmlString(false));
            }
        }
        static Installed Apply(Store store, Release release, byte[] bytes)
        {
            using (var source = new MemoryStream(bytes))
                return store.Install(release,source,(n,size)=>{},CancellationToken.None,()=>false);
        }
        static void Exercise(string dir)
        {
            using (var key = new RSACryptoServiceProvider(3072,new CspParameters(24)))
            {
                key.PersistKeyInCsp = false;
                string pub=key.ToXmlString(false);
                var store = new Store(dir,pub);
                byte[] good=Payload(null,true);
                var one=Sign(key,"0.3.0",good);
                var two=Sign(key,"0.3.1",good);
                var three=Sign(key,"0.4.0",good);
                var local = Apply(store,one,good);
                Check(local.Complete() && !store.Needed(one),"first install and offline lookup");
                Check(store.OwnsExecutable(local.Executable) &&
                    store.OwnsExecutable(Path.Combine(local.DirectoryName,@"Windows\ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe")) &&
                    !store.OwnsExecutable(Path.Combine(dir+"-preview","ForestPatrol.exe")) &&
                    !store.OwnsExecutable(Path.Combine(dir,"..","tests","ForestPatrol.exe")),
                    "only a running game in this installation blocks the update");
                Check(!GitHub.Allowed(new Uri("http://github.com/a")) &&
                    !GitHub.Allowed(new Uri("https://github.com.other.test/")) &&
                    !GitHub.Allowed(new Uri("https://sub@github.com/")) &&
                    GitHub.Allowed(new Uri(two.Url)),"fixed HTTPS release locations");
                Reject(()=>new Release(one.Record.Replace("0.3.0","0.4.1"),pub),"edited manifest");
                Reject(()=>new Release(one.Record,Release.Resource("Release.pub")),"unrecognized signer");
                Reject(()=>Apply(store,two,new byte[]{0,1,2}),"partial download");
                byte[] bad=(byte[])good.Clone();
                bad[0]^=1;
                Reject(()=>Apply(store,two,bad),"corrupted ZIP");
                Reject(()=>Apply(store,Sign(key,"0.3.0",bad),bad),"same version with changed digest");
                foreach (var entry in new [] { "Windows/../../outside.txt", "/Windows/abs.dll", "Windows/a:b",
                    "Windows/../evil", "Windows/test/con.dll", "Windows/FORESTPATROL.EXE", @"Windows/..\evil.exe", null })
                {
                    byte[] unsafeZip=Payload(entry,entry!=null);
                    Reject(()=>Apply(store,Sign(key,"0.3.1",unsafeZip),unsafeZip),entry ?? "missing assets");
                }
                using (var cancel = new CancellationTokenSource())
                {
                    Reject(()=>store.Install(two,new MemoryStream(good),(n,size)=>cancel.Cancel(),
                        cancel.Token,()=>false),"cancelled update");
                }
                Reject(()=>store.Install(two,new MemoryStream(good),(n,size)=>{},CancellationToken.None,
                    ()=>true),"game already running");
                int checks=0;
                Reject(()=>store.Install(two,new MemoryStream(good),(n,size)=>{},CancellationToken.None,
                    ()=>++checks>1),"game started during update");
                Check(store.Best().DirectoryName==local.DirectoryName && Directory.GetDirectories(dir).Length==1 &&
                    Directory.GetFiles(dir,"*.part").Length==0,"previous game intact and staging cleaned");
                var second=Apply(store,two,good);
                Check(store.Load(true).DirectoryName==local.DirectoryName && store.Best().DirectoryName==second.DirectoryName,
                    "atomic activation with prior build retained");
                Reject(()=>Apply(store,one,good),"downgrade");
                var third=Apply(store,three,good);
                Check(!Directory.Exists(local.DirectoryName) && Directory.GetDirectories(dir).Length==2,"bounded version history");
                File.Delete(third.Executable);
                Check(store.Best().DirectoryName==second.DirectoryName,"fallback when current build is missing");
                Apply(store,three,good);
                Check(store.Load(true).DirectoryName==second.DirectoryName,"repair preserves fallback");
            }
        }
        [STAThread]
        public static int Main(string[] args)
        {
            string dir=Path.Combine(Path.GetTempPath(),"ForestPatrol-test-"+Guid.NewGuid().ToString("N"));
            try
            {
                Exercise(dir);
                string demo=Path.Combine(dir,"demo");
                Directory.CreateDirectory(demo);
                string current=System.Reflection.Assembly.GetExecutingAssembly().Location;
                Shortcut.Create(demo,demo,current);
                Check(File.Exists(Path.Combine(demo,"ForestPatrol-Launcher.exe")) &&
                    File.Exists(Path.Combine(demo,"Ardennes - Forest Patrol.lnk")),"shortcut to a persistent launcher");
                Reject(()=>Shortcut.Create(demo,demo,current),"existing shortcut protected");
                string manifest=Path.Combine(args[0],"ForestPatrol.update");
                if (File.Exists(manifest))
                {
                    string key=Release.Resource("Release.pub");
                    var actual = new Release(File.ReadAllText(manifest),key);
                    var destination = new Store(Path.Combine(dir,"signed"),key);
                    using (var input=File.OpenRead(Path.Combine(args[0],"ForestPatrol-Windows.zip")))
                    {
                        var install=destination.Install(actual,input,(n,total)=>{},CancellationToken.None,()=>false);
                        Check(install.Complete() && !destination.Needed(actual),"real signed Windows build "+actual.Number);
                    }
                }
                return 0;
            }
            catch (Exception error) { Console.Error.WriteLine(error); return 1; }
            finally { if (Directory.Exists(dir)) Directory.Delete(dir,true); }
        }
    }
}
