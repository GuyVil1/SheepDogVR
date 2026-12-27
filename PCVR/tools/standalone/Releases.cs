using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace SheepDogVR {
    public sealed class PackageInfo {
        public string Version { get; set; }
        public string Channel { get; set; }
        public string Commit { get; set; }
        public int PackSchema { get; set; }
    }

    public sealed class InstalledVersions {
        public string Active { get; set; }
        public string Previous { get; set; }
    }

    internal sealed class SemanticVersion : IComparable<SemanticVersion> {
        internal readonly string Tag;
        private readonly string major;
        private readonly string minor;
        private readonly string patch;
        private readonly string[] prerelease;
        private readonly string build;

        private SemanticVersion(string tag, string major, string minor, string patch, string prerelease, string build) {
            Tag = tag;
            this.major = major;
            this.minor = minor;
            this.patch = patch;
            this.prerelease = prerelease == null ? null : prerelease.Split('.');
            this.build = build;
        }

        internal static SemanticVersion Parse(string tag) {
            Match match = tag == null ? Match.Empty : Regex.Match(tag,
                @"\Av(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?(?:\+([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?\z");
            if (!match.Success) throw new InvalidDataException("Numéro de version attendu : vX.Y.Z avec un suffixe SemVer facultatif.");
            string prerelease = match.Groups[4].Success ? match.Groups[4].Value : null;
            if (prerelease != null && prerelease.Split('.').Any(IsNumericWithLeadingZero))
                throw new InvalidDataException("Un identifiant numérique de préversion SemVer ne peut pas commencer par zéro.");
            return new SemanticVersion(tag, match.Groups[1].Value, match.Groups[2].Value, match.Groups[3].Value,
                prerelease, match.Groups[5].Success ? match.Groups[5].Value : null);
        }

        private static bool IsNumericWithLeadingZero(string value) {
            return value.Length > 1 && value[0] == '0' && value.All(character => character >= '0' && character <= '9');
        }

        private static int CompareNumeric(string left, string right) {
            int leftStart = left.TrimStart('0').Length;
            int rightStart = right.TrimStart('0').Length;
            if (leftStart != rightStart) return leftStart.CompareTo(rightStart);
            return String.CompareOrdinal(left.TrimStart('0'), right.TrimStart('0'));
        }

        private static bool IsNumeric(string value) {
            return value.Length != 0 && value.All(character => character >= '0' && character <= '9');
        }

        public int CompareTo(SemanticVersion other) {
            if (other == null) return 1;
            int result = CompareNumeric(major, other.major);
            if (result != 0) return result;
            result = CompareNumeric(minor, other.minor);
            if (result != 0) return result;
            result = CompareNumeric(patch, other.patch);
            if (result != 0) return result;
            if (prerelease == null) return other.prerelease == null ? 0 : 1;
            if (other.prerelease == null) return -1;
            for (int index = 0; index < Math.Min(prerelease.Length, other.prerelease.Length); index++) {
                string left = prerelease[index];
                string right = other.prerelease[index];
                bool leftNumeric = IsNumeric(left);
                bool rightNumeric = IsNumeric(right);
                if (leftNumeric && rightNumeric) result = CompareNumeric(left, right);
                else if (leftNumeric != rightNumeric) result = leftNumeric ? -1 : 1;
                else result = String.CompareOrdinal(left, right);
                if (result != 0) return result;
            }
            return prerelease.Length.CompareTo(other.prerelease.Length);
        }

        public override string ToString() {
            return major + "." + minor + "." + patch +
                (prerelease == null ? "" : "-" + String.Join(".", prerelease)) +
                (build == null ? "" : "+" + build);
        }

        public static bool operator <=(SemanticVersion left, SemanticVersion right) { return left.CompareTo(right) <= 0; }
        public static bool operator >=(SemanticVersion left, SemanticVersion right) { return left.CompareTo(right) >= 0; }
        public static bool operator <(SemanticVersion left, SemanticVersion right) { return left.CompareTo(right) < 0; }
        public static bool operator >(SemanticVersion left, SemanticVersion right) { return left.CompareTo(right) > 0; }
    }

    internal sealed class Release {
        internal SemanticVersion Version;
        internal Uri Download;
        internal string Digest;
        internal long Length;
    }

    internal sealed class Releases {
        internal const string Official = "GuyVil1/SheepDogVR";
        internal const string AssetName = "SheepDogVR-Windows-x64.zip";
        private const long MaxArchive = 512L * 1024 * 1024;
        private const long MaxExpanded = 1024L * 1024 * 1024;
        private readonly string install;
        private readonly string stored;
        private readonly string pointer;

        internal Releases(string install) {
            this.install = install;
            stored = Path.Combine(install, "versions");
            pointer = Path.Combine(install, "active.json");
        }

        internal InstalledVersions State() {
            if (!File.Exists(pointer)) return new InstalledVersions { Active = "base" };
            var state = Files.Json.Deserialize<InstalledVersions>(File.ReadAllText(pointer));
            if (state == null || !ValidId(state.Active) || (state.Previous != null && !ValidId(state.Previous)))
                throw new InvalidDataException("Sélecteur de versions invalide.");
            return state;
        }

        private static bool ValidId(string id) {
            return id != null && (id == "base" || Regex.IsMatch(id, @"\Av[0-9A-Za-z.+-]+-[a-f0-9]{32}\z"));
        }

        internal string DirectoryFor(string id) {
            if (!ValidId(id)) throw new InvalidDataException("Identifiant de version invalide.");
            if (id == "base") return install;
            string directory = Path.Combine(stored, id);
            RequirePlainDirectory(stored);
            RequirePlainDirectory(directory);
            return directory;
        }

        internal static PackageInfo PackageAt(string directory) {
            var metadata = Files.Json.Deserialize<PackageInfo>(File.ReadAllText(Path.Combine(directory, "package.json")));
            if (metadata == null || metadata.PackSchema < 1) throw new InvalidDataException("Manifeste du paquet invalide.");
            VersionNumber(metadata.Version);
            return metadata;
        }

        internal void Rollback() {
            var state = State();
            if (state.Previous == null) throw new InvalidOperationException("Aucune version précédente enregistrée.");
            string target = DirectoryFor(state.Previous);
            PackageAt(target);
            VerifyFiles(target, state.Previous != "base");
            Files.Write(pointer, Files.Json.Serialize(new InstalledVersions { Active = state.Previous, Previous = state.Active }));
        }

        internal static bool ValidRepository(string repository) {
            return !String.IsNullOrEmpty(repository) && Regex.IsMatch(repository, @"\A[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_][A-Za-z0-9_.-]*\z") && !repository.EndsWith(".git", StringComparison.OrdinalIgnoreCase);
        }

        internal static SemanticVersion VersionNumber(string version) {
            return SemanticVersion.Parse(version);
        }

        internal static Release ParseRelease(string json, string repository) {
            if (!ValidRepository(repository)) throw new InvalidOperationException("Dépôt GitHub SheepDogVR non configuré.");
            var data = Files.Json.Deserialize<GitHubRelease>(json);
            if (data == null || data.draft) throw new InvalidDataException("Aucune Release publiée compatible.");
            SemanticVersion version = VersionNumber(data.tag_name);
            var asset = (data.assets ?? new GitHubAsset[0]).SingleOrDefault(item => item.name == AssetName);
            string expected = "https://github.com/" + repository + "/releases/download/" + data.tag_name + "/" + AssetName;
            if (asset == null || asset.state != "uploaded" || !String.Equals(expected, asset.browser_download_url, StringComparison.OrdinalIgnoreCase) ||
                asset.size <= 0 || asset.size > MaxArchive || asset.digest == null ||
                !Regex.IsMatch(asset.digest, @"\Asha256:[0-9a-fA-F]{64}\z"))
                return new Release { Version = version };
            return new Release { Version = version, Download = new Uri(expected), Digest = asset.digest.Substring(7), Length = asset.size };
        }

        // A release may concern only Quest, or be an old preview or Manager package.
        internal static Release Latest(string json) {
            var releases = Files.Json.Deserialize<GitHubRelease[]>(json);
            Release best = null;
            foreach (var item in releases ?? new GitHubRelease[0]) {
                if (item == null || item.draft || item.prerelease ||
                    !Regex.IsMatch(item.tag_name ?? "", @"\Av1\.(0|[1-9]\d*)\.(0|[1-9]\d*)\z")) continue;
                if (item.assets == null || !item.assets.Any(a => a != null && a.name == AssetName)) continue;
                var release = ParseRelease(Files.Json.Serialize(item), Official);
                if (best == null || best.Version < release.Version) best = release;
            }
            if (best == null || best.Download == null)
                throw new InvalidDataException("Aucune version PCVR x64 vérifiable. L’installation actuelle reste disponible.");
            return best;
        }

        internal static Release Check(string repository) {
            if (repository != Official) throw new InvalidOperationException("Dépôt officiel requis.");
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            using (var buffer = new MemoryStream()) {
                Fetch(new Uri("https://api.github.com/repos/" + Official + "/releases?per_page=30"), buffer, 1800000, true);
                return Latest(Encoding.UTF8.GetString(buffer.ToArray()));
            }
        }

        internal PackageInfo DownloadAndInstall(Release release, Action<int> progress = null) {
            return StageDownload(release, stream => Fetch(release.Download, stream, release.Length, false, progress));
        }

        internal PackageInfo StageDownload(Release release, Action<Stream> receive) {
            if (release.Download == null) throw new InvalidDataException("Cette Release ne fournit pas de paquet Windows vérifiable.");
            LocalGame.CheckGameIsClosed();
            Directory.CreateDirectory(stored);
            RequirePlainDirectory(stored);
            string zip = Path.Combine(stored, "download-" + Guid.NewGuid().ToString("N") + ".zip");
            try {
                using (var stream = new FileStream(zip, FileMode.CreateNew, FileAccess.Write))
                    receive(stream);
                return InstallVerified(zip, release);
            } finally {
                if (File.Exists(zip)) File.Delete(zip);
            }
        }

        internal PackageInfo InstallVerified(string zip, Release release) {
            LocalGame.CheckGameIsClosed();
            if (new FileInfo(zip).Length != release.Length || !String.Equals(Files.Sha256(zip), release.Digest, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Le téléchargement ne correspond pas à la taille ou au SHA-256 de la Release.");
            var old = State();
            if (release.Version <= VersionNumber(PackageAt(DirectoryFor(old.Active)).Version))
                throw new InvalidOperationException("La Release doit être plus récente que l'installation active.");
            Directory.CreateDirectory(stored);
            RequirePlainDirectory(stored);
            string id = release.Version.Tag + "-" + Guid.NewGuid().ToString("N");
            string work = Path.Combine(stored, "staging-" + id);
            string ready = Path.Combine(stored, id);
            Directory.CreateDirectory(work);
            try {
                Extract(zip, work);
                VerifyFiles(work, true);
                var package = PackageAt(work);
                if (package.PackSchema != 1)
                    throw new InvalidDataException("Format des packs incompatible avec cette version.");
                if (!String.Equals(VersionNumber(package.Version).Tag, release.Version.Tag, StringComparison.Ordinal))
                    throw new InvalidDataException("Le paquet annonce une version différente de la Release.");
                LocalGame.CheckGameIsClosed();
                Directory.Move(work, ready);
                Files.Write(pointer, Files.Json.Serialize(new InstalledVersions { Active = id, Previous = old.Active }));
                return package;
            } finally {
                if (Directory.Exists(work)) Directory.Delete(work, true);
            }
        }

        private static void Fetch(Uri url, Stream target, long limit, bool metadata, Action<int> progress = null) {
            using (var handler = new HttpClientHandler { AllowAutoRedirect = false })
            using (var http = new HttpClient(handler))
            using (var timeout = new CancellationTokenSource(metadata ? TimeSpan.FromSeconds(15) : TimeSpan.FromMinutes(8))) {
                http.DefaultRequestHeaders.UserAgent.ParseAdd("SheepDogVR-Windows");
                http.DefaultRequestHeaders.Accept.ParseAdd(metadata ? "application/vnd.github+json" : "application/octet-stream");
                for (int attempt = 0; attempt < 4; attempt++) {
                    using (var response = http.GetAsync(url, HttpCompletionOption.ResponseHeadersRead, timeout.Token).GetAwaiter().GetResult()) {
                        if ((int)response.StatusCode >= 300 && (int)response.StatusCode < 400) {
                            var location = response.Headers.Location;
                            if (metadata || location == null || !location.IsAbsoluteUri || location.Scheme != "https" ||
                                !location.IsDefaultPort || location.UserInfo.Length != 0 ||
                                (location.Host != "release-assets.githubusercontent.com" && location.Host != "objects.githubusercontent.com"))
                                throw new IOException("Redirection GitHub inattendue.");
                            url = location;
                            continue;
                        }
                        if (metadata && response.StatusCode == HttpStatusCode.NotFound)
                            throw new IOException("Dépôt privé ou inaccessible. Vous pouvez jouer hors ligne.");
                        if (response.StatusCode != HttpStatusCode.OK)
                            throw new IOException("GitHub indisponible (HTTP " + (int)response.StatusCode + "). Réessayez plus tard.");
                        if (response.Content.Headers.ContentLength.HasValue &&
                            (metadata ? response.Content.Headers.ContentLength > limit : response.Content.Headers.ContentLength != limit))
                            throw new InvalidDataException("Taille de téléchargement incorrecte.");
                        using (var source = response.Content.ReadAsStreamAsync().GetAwaiter().GetResult())
                            using (timeout.Token.Register(() => source.Dispose()))
                            CopyLimited(source, target, limit, timeout.Token, progress);
                        return;
                    }
                }
                throw new IOException("Trop de redirections GitHub.");
            }
        }

        internal static void CopyLimited(Stream from, Stream to, long limit, CancellationToken token, Action<int> progress = null) {
            var buffer = new byte[65536];
            long total = 0;
            int count;
            while ((count = from.ReadAsync(buffer, 0, buffer.Length, token).GetAwaiter().GetResult()) != 0) {
                total += count;
                if (total > limit) throw new InvalidDataException("Taille maximale du fichier dépassée.");
                to.Write(buffer, 0, count);
                if (progress != null) progress((int)(total * 100 / limit));
            }
        }

        private static void RequirePlainDirectory(string directory) {
            if ((File.GetAttributes(directory) & (FileAttributes.Directory | FileAttributes.ReparsePoint)) != FileAttributes.Directory)
                throw new IOException("Dossier de versions redirigé ou invalide.");
        }

        private static string ValidRelative(string name) {
            if (name.Length > 240) throw new InvalidDataException("Nom de fichier trop long dans le paquet.");
            foreach (string part in name.Split('/')) {
                if (!Regex.IsMatch(part, @"\A[A-Za-z0-9_.-]+\z") || part.EndsWith(".", StringComparison.Ordinal) ||
                    Regex.IsMatch(part.Split('.')[0], @"\A(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])\z", RegexOptions.IgnoreCase))
                    throw new InvalidDataException("Chemin inattendu dans le paquet : " + name);
            }
            return name.Replace('/', Path.DirectorySeparatorChar);
        }

        private static void Extract(string zip, string folder) {
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            using (var source = ZipFile.OpenRead(zip)) {
                if (source.Entries.Count > 4096) throw new InvalidDataException("Trop de fichiers dans le paquet.");
                long total = 0;
                foreach (var entry in source.Entries) {
                    string name = ValidRelative(entry.FullName);
                    if (!seen.Add(name) || ((entry.ExternalAttributes >> 16) & 0xF000) == 0xA000 ||
                        (entry.ExternalAttributes & (int)FileAttributes.ReparsePoint) != 0 || entry.Length > MaxExpanded - total)
                        throw new InvalidDataException("Entrée ZIP invalide ou dupliquée : " + entry.FullName);
                    total += entry.Length;
                    string target = Path.Combine(folder, name);
                    Directory.CreateDirectory(Path.GetDirectoryName(target));
                    using (var output = new FileStream(target, FileMode.CreateNew, FileAccess.Write))
                    using (var data = entry.Open()) CopyLimited(data, output, entry.Length, CancellationToken.None);
                    if (new FileInfo(target).Length != entry.Length) throw new InvalidDataException("Fichier ZIP tronqué.");
                }
            }
        }

        internal static void VerifyFiles(string package, bool exact) {
            string list = Path.Combine(package, "package.sha256");
            var entries = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string line in File.ReadLines(list)) {
                var match = Regex.Match(line, @"\A([a-f0-9]{64}) \*(.+)\z");
                if (!match.Success) throw new InvalidDataException("Liste SHA-256 du paquet illisible.");
                string path = ValidRelative(match.Groups[2].Value);
                if (!entries.Add(path) || Files.Sha256(Path.Combine(package, path)) != match.Groups[1].Value)
                    throw new InvalidDataException("Empreinte invalide dans le paquet : " + path);
            }
            foreach (string file in new[] { "SheepDogVR.exe", "package.json", @"runtime\SheepD3D.exe", @"runtime\SheepLauncher.exe", @"runtime\python\python.exe", @"runtime\upscale\upscale.py" }) {
                if (!entries.Contains(file)) throw new InvalidDataException("Fichier indispensable absent : " + file);
            }
            if (!exact) return;
            entries.Add("package.sha256");
            if (Directory.EnumerateFiles(package, "*", SearchOption.AllDirectories)
                .Any(file => !entries.Contains(file.Substring(package.Length + 1))))
                throw new InvalidDataException("Le paquet contient des fichiers qui ne figurent pas dans sa liste d'empreintes.");
        }

        public sealed class GitHubRelease {
            public bool draft { get; set; }
            public bool prerelease { get; set; }
            public string tag_name { get; set; }
            public GitHubAsset[] assets { get; set; }
        }

        public sealed class GitHubAsset {
            public string name { get; set; }
            public string state { get; set; }
            public string browser_download_url { get; set; }
            public string digest { get; set; }
            public long size { get; set; }
        }
    }
}
