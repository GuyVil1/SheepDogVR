using System;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Windows.Forms;

namespace SheepDogVR {
    internal static class StandaloneChecks {
        [STAThread]
        public static void Main(string[] args) {
            if (args.Length == 4 && args[0] == "--upgrade") {
                Upgrade(args[1],args[2],args[3]);
                return;
            }
            if (args.Length == 1 && args[0] == "--versions") {
                VersionChecks();
                return;
            }
            string packagePath = Path.GetFullPath(args[0]);
            string archive = Path.GetFullPath(args[1]);
            string game = Path.GetFullPath(args[2]);
            string root = Path.GetFullPath(args[3]);
            Directory.CreateDirectory(root);
            Releases.VerifyFiles(packagePath, true);
            LocalGame.RequireBundledAnime(packagePath);
            var package = Releases.PackageAt(packagePath);
            string source = Path.Combine(root, "seed");
            Directory.CreateDirectory(source);
            Reject(() => LocalGame.RequireBundledAnime(source), "missing Anime files do not select CPU or a system tool");
            File.WriteAllText(Path.Combine(source, "Progress.dat"), "three isolated test slots");
            File.WriteAllText(Path.Combine(source, "VrOptions.dat"), "isolated preferences");
            string profile = Path.Combine(root, "profile");
            var local = new LocalGame(profile);
            local.Preferences.GameDirectory = game;
            local.SavePreferences();
            local.Import(source);
            var nextRun = new LocalGame(profile);
            Assert(nextRun.Preferences.GameDirectory == game, "first and second launch remember the game directory");
            nextRun.Preferences.OpenXrLoader = @"C:\Tools\openxr_loader.dll";
            nextRun.SavePreferences();
            Assert(new LocalGame(profile).Preferences.OpenXrLoader == nextRun.Preferences.OpenXrLoader, "changed OpenXR path persists");
            string gameKey = LocalGame.SourceKey(game);
            Assert(gameKey.Length == 64, "PC data identity");
            string cpu = local.PackFor(gameKey, package.PackSchema, LocalGame.CpuPack);
            string anime = local.PackFor(gameKey, package.PackSchema, LocalGame.AnimePack);
            string reference = local.PackFor(gameKey, package.PackSchema, LocalGame.ReferencePack);
            Directory.CreateDirectory(Path.Combine(cpu, "retexture"));
            File.WriteAllText(Path.Combine(cpu, "pack.json"), "{\"schema\":1,\"method\":\"local-cpu-x4\"}");
            Assert(cpu != anime && anime != reference &&
                LocalGame.PackReady(cpu, package.PackSchema, LocalGame.CpuPack, gameKey) &&
                !LocalGame.PackReady(cpu, package.PackSchema, LocalGame.AnimePack, gameKey), "existing CPU packs remain explicit previews");
            Directory.CreateDirectory(Path.Combine(anime, "retexture"));
            File.WriteAllText(Path.Combine(anime, "pack.json"), Files.Json.Serialize(new { schema = package.PackSchema, method = LocalGame.AnimePack, source_key = gameKey }));
            Assert(LocalGame.PackReady(anime, package.PackSchema, LocalGame.AnimePack, gameKey) &&
                !LocalGame.PackReady(anime, package.PackSchema, LocalGame.AnimePack, new string('0', 64)), "Anime pack must match the game source");
            local.Preferences.TexturePackMethod = LocalGame.AnimePack;
            local.SavePreferences();
            Assert(new LocalGame(profile).Preferences.TexturePackMethod == LocalGame.AnimePack, "texture method persists");
            Reject(() => LocalGame.SourceKey(source), "unknown source");
            Reject(() => local.Import(source), "second import must not overwrite progress");
            string save = Path.Combine(local.Profile, "Progress.dat");
            string checksum = Files.Sha256(save);
            Assert(checksum == Files.Sha256(Path.Combine(source, "Progress.dat")), "profile copied without touching source");

            const string repository = "local-fixture/project";
            string zipHash = Files.Sha256(archive);
            string download = "https://github.com/" + repository + "/releases/download/" + package.Version + "/" + Releases.AssetName;
            var metadata = new Releases.GitHubRelease { tag_name = package.Version,
                assets = new[] { new Releases.GitHubAsset { name = Releases.AssetName, state = "uploaded",
                    browser_download_url = download, digest = "sha256:" + zipHash, size = new FileInfo(archive).Length } } };
            Release release = Releases.ParseRelease(Files.Json.Serialize(metadata), repository);
            Assert(release.Download != null && release.Digest == zipHash, "GitHub asset and checksum parsed");
            metadata.assets[0].digest = null;
            Assert(Releases.ParseRelease(Files.Json.Serialize(metadata), repository).Download == null, "missing digest disables install");
            Reject(() => Releases.Check(""), "offline without configured repository");

            string install = Path.Combine(root, "installation");
            Directory.CreateDirectory(install);
            // This local fixture models the preceding version and uses independent hashes.
            string[] oldFiles = { "SheepDogVR.exe", @"runtime\SheepD3D.exe", @"runtime\SheepLauncher.exe",
                @"runtime\python\python.exe", @"runtime\upscale\upscale.py", "package.json" };
            foreach (string file in oldFiles) {
                string path = Path.Combine(install, file);
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                File.WriteAllText(path, file == "package.json" ? "{\"Version\":\"v0.3.0\",\"Channel\":\"fixture\",\"PackSchema\":1}" : file);
            }
            File.WriteAllLines(Path.Combine(install, "package.sha256"), oldFiles.Select(file =>
                Files.Sha256(Path.Combine(install, file)) + " *" + file.Replace('\\', '/')));
            var releases = new Releases(install);
            Reject(() => releases.InstallVerified(archive, new Release { Version = release.Version, Length = release.Length,
                Digest = new string('0', 64) }), "wrong download checksum");
            Assert(releases.State().Active == "base", "failed download preserves active install");
            string malformed = Path.Combine(root, "invalid.zip");
            using (var zip = ZipFile.Open(malformed, ZipArchiveMode.Create)) zip.CreateEntry("invalid:entry");
            Reject(() => releases.InstallVerified(malformed, new Release { Version = release.Version,
                Length = new FileInfo(malformed).Length, Digest = Files.Sha256(malformed) }), "invalid ZIP cannot be activated");
            Assert(releases.State().Active == "base", "extraction failure preserves active install");
            var activated = releases.InstallVerified(archive, release);
            Assert(activated.Version == package.Version, "real package activated through simulated release");
            Assert(releases.State().Previous == "base", "backup retained");
            releases.Rollback();
            Assert(releases.State().Active == "base", "rollback to base");
            Assert(checksum == Files.Sha256(save), "save unchanged through install and rollback");

            Application.EnableVisualStyles();
            using (var form = new MainForm(packagePath, packagePath, local, releases, null)) {
                form.CreateControl();
                Assert(form.Text == "SheepDogVR", "native window constructed");
                var layout = (TableLayoutPanel)form.Controls[0];
                var cover = layout.Controls.OfType<PictureBox>().Single();
                var tabs = layout.Controls.OfType<TabControl>().Single();
                Assert(cover.Image != null && cover.SizeMode == PictureBoxSizeMode.Zoom, "embedded cover decoded");
                form.Size = form.MinimumSize;
                form.PerformLayout();
                Assert(cover.Width > 0 && !cover.Bounds.IntersectsWith(tabs.Bounds), "cover and controls fit at minimum size");
            }
            string executable = Path.Combine(packagePath, "SheepDogVR.exe");
            using (var icon = Icon.ExtractAssociatedIcon(executable))
                Assert(icon != null && icon.Width > 0, "launcher icon can be loaded by Windows");
            string shortcutPath = Path.Combine(root, "SheepDogVR.lnk");
            MainForm.WriteShortcut(packagePath, shortcutPath);
            dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
            dynamic shortcut = shell.CreateShortcut(shortcutPath);
            Assert(shortcut.TargetPath == executable && shortcut.WorkingDirectory == packagePath &&
                shortcut.IconLocation == executable + ",0", "Start Menu shortcut target and icon");
            Console.WriteLine("PASS package, PC source, settings, import, native form, branding, shortcut, offline and release rollback");
        }

        private static void VersionChecks() {
            Assert(Releases.VersionNumber("v1.1.6").Tag == "v1.1.6", "stable SemVer version accepted");
            Assert(Releases.VersionNumber("v1.1.6-rc.3").Tag == "v1.1.6-rc.3", "release candidate accepted");
            Assert(Releases.VersionNumber("v1.1.6-rc.3+windows.1").Tag == "v1.1.6-rc.3+windows.1", "build metadata accepted");
            Assert(Releases.VersionNumber("v1.1.6-rc.3") < Releases.VersionNumber("v1.1.6"), "stable version sorts after prerelease");
            Assert(Releases.VersionNumber("v1.1.6-rc.10") > Releases.VersionNumber("v1.1.6-rc.2"), "numeric prerelease identifiers sort numerically");
            Assert(Releases.VersionNumber("v1.1.6+build.1").CompareTo(Releases.VersionNumber("v1.1.6+build.2")) == 0,
                "build metadata does not change SemVer precedence");
            foreach (string invalid in new[] { null, "1.1.6", "v1.1", "v1.1.6.1", "v01.1.6", "v1.1.6-01", "v1.1.6-rc..3", "v1.1.6+" })
                Reject(() => Releases.VersionNumber(invalid), "invalid SemVer rejected: " + (invalid ?? "null"));

            var preview = new Releases.GitHubRelease { tag_name = "v1.1.6-rc.3", prerelease = true };
            Assert(Releases.ParseRelease(Files.Json.Serialize(preview), "local-fixture/project").Version.Tag == preview.tag_name,
                "GitHub prerelease metadata accepted without enabling unverified downloads");
            Console.WriteLine("PASS stable, prerelease, build metadata, precedence, invalid versions and GitHub prerelease metadata");
        }

        // A genuine RC9 tree, an offline GitHub response and the exact release ZIP.
        private static void Upgrade(string folder,string metadata,string archive) {
            var current = new Releases(folder);
            var prior = Releases.PackageAt(folder);
            var release = Releases.Latest(File.ReadAllText(metadata));
            Assert(release.Version > Releases.VersionNumber(prior.Version), "newer");
            Reject(() => current.StageDownload(release, s => {throw new IOException("offline");}), "offline");
            Reject(() => current.StageDownload(release, s => {s.WriteByte(3);throw new IOException("interrupted");}), "interrupted");
            Reject(() => current.StageDownload(release, s => s.SetLength(release.Length)), "same length corrupt file");
            Assert(current.State().Active=="base" && !Directory.EnumerateFiles(Path.Combine(folder,"versions")).Any(),"staging cleanup");
            var installed = current.StageDownload(release, s => {
                using(var input=File.OpenRead(archive)) Releases.CopyLimited(input,s,release.Length,System.Threading.CancellationToken.None);
            });
            Assert(release.Version.CompareTo(Releases.VersionNumber(installed.Version))==0,"current");
            Reject(() => current.InstallVerified(archive,release),"reinstall rejected");
            string active=current.DirectoryFor(current.State().Active);
            Releases.VerifyFiles(active,true);
            current.Rollback();
            Assert(current.State().Active=="base","rollback");
            current.Rollback();
            Assert(current.DirectoryFor(current.State().Active)==active,"reactivate");
            Console.WriteLine("PASS offline, interrupted, corrupt, upgrade, current, rollback, restore: "+active);
        }

        private static void Assert(bool condition, string detail) {
            if (!condition) throw new InvalidOperationException("FAIL " + detail);
        }

        private static void Reject(Action work, string detail) {
            try { work(); }
            catch (Exception error) when (error is IOException || error is InvalidOperationException || error is InvalidDataException) { return; }
            throw new InvalidOperationException("FAIL " + detail);
        }
    }
}
