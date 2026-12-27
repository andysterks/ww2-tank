using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace ForestPatrol
{
    internal sealed class Release
    {
        public const string Origin = "https://github.com/andysterks/ww2-tank/releases/";
        public const string Latest = Origin + "latest/download/ForestPatrol.update";
        public readonly Version Number;
        public readonly long Length;
        public readonly string Digest, Record;
        public string Url { get { return Origin + "download/windows-v" + Number + "/ForestPatrol-Windows.zip"; } }

        public static string Resource(string name)
        {
            using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
            using (var sr = new StreamReader(s, Encoding.UTF8)) return sr.ReadToEnd();
        }

        public Release(string record, string key)
        {
            string[] fields = record.Split('\n');
            if (record.Length > 2048 || fields.Length != 6 || fields[0] != "ForestPatrol/Windows/1" ||
                !Regex.IsMatch(fields[1], @"\A[0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6}\z") ||
                !Regex.IsMatch(fields[2], @"\A[0-9]{1,10}\z") ||
                !Regex.IsMatch(fields[3], @"\A[A-F0-9]{64}\z") ||
                !Regex.IsMatch(fields[4], @"\A[A-Za-z0-9+/]{512}\z") || fields[5] != "")
                throw new InvalidDataException("Invalid update manifest.");
            Number = Version.Parse(fields[1]);
            Length = long.Parse(fields[2], CultureInfo.InvariantCulture);
            if (Number.ToString() != fields[1] || Length < 1 || Length > (1L << 30))
                throw new InvalidDataException("Unexpected package version or size.");
            Digest = fields[3];
            byte[] body = Encoding.ASCII.GetBytes(string.Join("\n",fields,0,4) + "\n");
            using (var rsa = new RSACryptoServiceProvider(new CspParameters(24)))
            {
                rsa.PersistKeyInCsp = false;
                rsa.FromXmlString(key);
                if (rsa.KeySize != 3072 ||
                    !rsa.VerifyData(body, CryptoConfig.MapNameToOID("SHA256"), Convert.FromBase64String(fields[4])))
                    throw new InvalidDataException("Update signature did not match.");
            }
            Record = record;
        }
    }

    internal static class GitHub
    {
        public static bool Allowed(Uri uri)
        {
            if (uri.Scheme != Uri.UriSchemeHttps || !uri.IsDefaultPort || uri.UserInfo.Length != 0) return false;
            return uri.Host == "github.com" || uri.Host == "release-assets.githubusercontent.com" ||
                uri.Host == "objects.githubusercontent.com" || uri.Host == "github-releases.githubusercontent.com";
        }

        // Do not follow arbitrary Location headers or pass credentials.
        public static T Read<T>(string url, CancellationToken token, Func<Stream,T> read)
        {
            Uri uri = new Uri(url);
            for (int i=0; i<6 && Allowed(uri); ++i)
            {
                token.ThrowIfCancellationRequested();
                var req = (HttpWebRequest)WebRequest.Create(uri);
                req.UserAgent = "ForestPatrol-Windows/1";
                req.Timeout = 12000;
                req.ReadWriteTimeout = 20000;
                req.AllowAutoRedirect = false;
                req.UseDefaultCredentials = false;
                req.Headers[HttpRequestHeader.CacheControl] = "no-cache";
                using (token.Register(req.Abort))
                using (var reply = (HttpWebResponse)req.GetResponse())
                {
                    if ((int)reply.StatusCode >= 300 && (int)reply.StatusCode < 400)
                    {
                        uri = new Uri(uri, reply.Headers[HttpResponseHeader.Location]);
                        continue;
                    }
                    if (reply.StatusCode != HttpStatusCode.OK) throw new IOException("Unexpected download response.");
                    using (Stream input = reply.GetResponseStream()) return read(input);
                }
            }
            throw new InvalidDataException("Unexpected release location.");
        }
        public static Release Check(CancellationToken token)
        {
            return Read(Release.Latest, token, input => {
                byte[] bytes = new byte[2049];
                int length = 0, n;
                while (length < bytes.Length && (n = input.Read(bytes,length,bytes.Length-length)) > 0) length += n;
                return new Release(Encoding.ASCII.GetString(bytes,0,length),Release.Resource("Release.pub"));
            });
        }
    }

    internal sealed class Installed
    {
        public readonly Release Build;
        public readonly string DirectoryName;
        public string Executable { get { return Path.Combine(DirectoryName, "Windows", "ForestPatrol.exe"); } }
        public Installed(Release release, string directory)
        {
            Build = release;
            DirectoryName = directory;
        }
        public bool Complete()
        {
            foreach (string file in new [] { "ForestPatrol.exe", "Playtest.txt",
                @"ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe",
                @"ForestPatrol\Content\Paks\ForestPatrol-Windows.pak",
                @"ForestPatrol\Content\Paks\ForestPatrol-Windows.ucas",
                @"ForestPatrol\Content\Paks\ForestPatrol-Windows.utoc" })
            {
                var info = new FileInfo(Path.Combine(DirectoryName,"Windows",file));
                if (!info.Exists || info.Length == 0) return false;
            }
            return true;
        }
    }

    internal sealed class Store
    {
        private readonly string root, publicKey;
        public Store(string path, string verifyKey)
        {
            root = Path.GetFullPath(path);
            Directory.CreateDirectory(root);
            publicKey = verifyKey;
        }
        public bool OwnsExecutable(string executable)
        {
            // A portable build or a test game in another folder cannot
            // be overwritten when this installation switches versions.
            string prefix = root.TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
            return Path.GetFullPath(executable).StartsWith(prefix,StringComparison.OrdinalIgnoreCase);
        }
        public Installed Load(bool previous)
        {
            string path = Path.Combine(root,previous ? "previous" : "current");
            try
            {
                if (!File.Exists(path) || new FileInfo(path).Length > 2300) return null;
                string record = File.ReadAllText(path);
                int split = record.IndexOf('\n');
                if (split != 32 || !Regex.IsMatch(record.Substring(0,32),@"\A[0-9a-f]{32}\z")) return null;
                var release = new Release(record.Substring(split+1),publicKey);
                var build = new Installed(release,Path.Combine(root,record.Substring(0,32)));
                return build.Complete() ? build : null;
            }
            catch (IOException) { return null; }
            catch (InvalidDataException) { return null; }
            catch (CryptographicException) { return null; }
        }
        public Installed Best() { return Load(false) ?? Load(true); }
        public bool Needed(Release release)
        {
            Installed existing = Best();
            if (existing == null) return true;
            int order = release.Number.CompareTo(existing.Build.Number);
            if (order < 0 || (order == 0 && release.Digest != existing.Build.Digest))
                throw new InvalidDataException("This release would replace a newer or different build.");
            return order > 0;
        }

        private static void Unpack(string file, string folder, CancellationToken token)
        {
            const long expandedLimit = 2L << 30;
            long total = 0;
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            using (var zip = ZipFile.OpenRead(file))
            {
                if (zip.Entries.Count < 1 || zip.Entries.Count > 4096)
                    throw new InvalidDataException("Unexpected file count.");
                foreach (var entry in zip.Entries)
                {
                    token.ThrowIfCancellationRequested();
                    var name = entry.FullName;
                    if (!name.StartsWith("Windows/", StringComparison.Ordinal) || name.Length > 220 ||
                        !seen.Add(name) || (entry.ExternalAttributes & 0xf0000000) == 0xa0000000 ||
                        entry.Length < 0 || entry.Length > expandedLimit-total)
                        throw new InvalidDataException("Unexpected archive entry.");
                    foreach (var part in name.Split('/'))
                        if (part == "" || part == "." || part == ".." || part.EndsWith(".") ||
                            part != part.Trim() || part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0 ||
                            Regex.IsMatch(part,@"^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(\.|$)",RegexOptions.IgnoreCase))
                            throw new InvalidDataException("Unsafe archive path.");
                    string dest = Path.GetFullPath(Path.Combine(folder,name));
                    if (!dest.StartsWith(folder + Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))
                        throw new InvalidDataException("Archive path outside the installation.");
                    Directory.CreateDirectory(Path.GetDirectoryName(dest));
                    using (var src = entry.Open())
                    using (var output = new FileStream(dest,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                    {
                        byte[] buffer = new byte[131072];
                        long remaining = entry.Length;
                        int n;
                        while ((n=src.Read(buffer,0,buffer.Length)) > 0)
                        {
                            token.ThrowIfCancellationRequested();
                            remaining -= n;
                            if (remaining < 0) throw new InvalidDataException("Expanded entry too long.");
                            output.Write(buffer,0,n);
                        }
                        if (remaining != 0) throw new InvalidDataException("Incomplete archive entry.");
                    }
                    total += entry.Length;
                }
            }
        }

        public Installed Install(Release release, Stream source, Action<long,long> progress,
            CancellationToken token, Func<bool> gameRunning)
        {
            // Verify against this installation's key even when called by a test harness.
            release = new Release(release.Record,publicKey);
            if (!Needed(release)) return Best();
            if (gameRunning()) throw new IOException("Close the game to update it.");
            string id = Guid.NewGuid().ToString("N");
            string folder = Path.Combine(root,id);
            string part = folder + ".part";
            string marker = folder + ".ready";
            bool complete = false;
            try
            {
                using (var hash = SHA256.Create())
                using (var dest = new FileStream(part,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                {
                    byte[] buffer = new byte[131072];
                    int n;
                    long count = 0;
                    while ((n=source.Read(buffer,0,buffer.Length)) > 0)
                    {
                        token.ThrowIfCancellationRequested();
                        count += n;
                        if (count > release.Length) throw new InvalidDataException("Download too large.");
                        hash.TransformBlock(buffer,0,n,buffer,0);
                        dest.Write(buffer,0,n);
                        progress(count,release.Length);
                    }
                    hash.TransformFinalBlock(buffer,0,0);
                    if (count != release.Length || BitConverter.ToString(hash.Hash).Replace("-","") != release.Digest)
                        throw new InvalidDataException("Download did not pass verification.");
                }
                token.ThrowIfCancellationRequested();
                progress(-1,release.Length);
                Directory.CreateDirectory(folder);
                Unpack(part,folder,token);
                var installed = new Installed(release,folder);
                if (!installed.Complete()) throw new InvalidDataException("Incomplete Windows game.");
                string current = Path.Combine(root,"current"), previous = Path.Combine(root,"previous");
                File.WriteAllText(marker,id + "\n" + release.Record,Encoding.ASCII);
                Installed older = Load(true);
                token.ThrowIfCancellationRequested();
                if (gameRunning()) throw new IOException("Close the game to finish updating.");
                if (File.Exists(current))
                {
                    bool rotate = Load(false) != null;
                    File.Replace(marker,current,rotate ? previous : null);
                    if (!rotate) older=null;
                }
                else { File.Move(marker,current); older=null; }
                complete=true;
                // Keep one known good version. Only prune an older managed
                // release, never paired game saves or a portable folder.
                if (older != null && older.DirectoryName != folder)
                {
                    var backup = Load(true);
                    if (backup != null && older.DirectoryName != backup.DirectoryName) RemoveOwnFolder(older.DirectoryName);
                }
                return installed;
            }
            finally
            {
                try { File.Delete(part); File.Delete(marker); } catch (IOException) { }
                if (!complete && Directory.Exists(folder)) RemoveOwnFolder(folder);
            }
        }

        private void RemoveOwnFolder(string folder)
        {
            try
            {
                string full = Path.GetFullPath(folder);
                if (!string.Equals(Path.GetDirectoryName(full),root,StringComparison.OrdinalIgnoreCase) ||
                    !Regex.IsMatch(Path.GetFileName(full),@"\A[0-9a-f]{32}\z") ||
                    (File.GetAttributes(full) & FileAttributes.ReparsePoint) != 0 ||
                    Directory.Exists(Path.Combine(full,"Windows","ForestPatrol","Saved"))) return;
                Directory.Delete(full,true);
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
    }
}
