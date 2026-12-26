using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Microsoft.Win32;

namespace SheepDogVR {
    internal static class Files {
        internal static readonly JavaScriptSerializer Json = new JavaScriptSerializer();

        internal static string Sha256(string path) {
            using (var stream = File.OpenRead(path))
            using (var hash = SHA256.Create())
                return Hex(hash.ComputeHash(stream));
        }

        internal static string Hex(byte[] value) {
            return BitConverter.ToString(value).Replace("-", "").ToLowerInvariant();
        }

        internal static void Write(string path, string value) {
            string staging = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try {
                File.WriteAllText(staging, value, new UTF8Encoding(false));
                if (File.Exists(path)) File.Replace(staging, path, null);
                else File.Move(staging, path);
            } finally {
                if (File.Exists(staging)) File.Delete(staging);
            }
        }

        internal static string Quote(string argument) {
            // These arguments are Windows paths. Escape trailing separators before the closing quote.
            if (argument.Contains("\"")) throw new ArgumentException("Chemin Windows invalide.");
            return "\"" + Regex.Replace(argument, @"\\+$", match => match.Value + match.Value) + "\"";
        }

        internal static bool IsInside(string path, string parent) {
            string prefix = Path.GetFullPath(parent).TrimEnd('\\', '/') + Path.DirectorySeparatorChar;
            return (Path.GetFullPath(path).TrimEnd('\\', '/') + Path.DirectorySeparatorChar)
                .StartsWith(prefix, StringComparison.OrdinalIgnoreCase);
        }
    }

    public sealed class LocalPreferences {
        public string GameDirectory { get; set; }
        public string OpenXrLoader { get; set; }
        public string TexturePackMethod { get; set; }
        public string Repository { get; set; }
    }

    internal sealed class LocalGame {
        internal const string AnimePack = "anime-hdv01-x4";
        internal const string ReferencePack = "reference-hdv01";
        internal const string CpuPack = "local-cpu-x4";
        internal readonly string Root;
        internal readonly string Profile;
        internal readonly string Packs;
        internal readonly string Logs;
        internal LocalPreferences Preferences;

        internal LocalGame(string root) {
            Root = root;
            Profile = Path.Combine(root, "save-data");
            Packs = Path.Combine(root, "packs");
            Logs = Path.Combine(root, "logs");
            Directory.CreateDirectory(Packs);
            Directory.CreateDirectory(Logs);
            string settings = Path.Combine(root, "launcher.json");
            Preferences = File.Exists(settings) ? Files.Json.Deserialize<LocalPreferences>(File.ReadAllText(settings)) : new LocalPreferences();
            if (Preferences == null) throw new InvalidDataException("Préférences du lanceur illisibles.");
        }

        internal void SavePreferences() {
            Files.Write(Path.Combine(Root, "launcher.json"), Files.Json.Serialize(Preferences));
        }

        internal static void CheckGameIsClosed() {
            foreach (string name in new[] { "SheepD3D", "SheepLauncher" }) {
                Process[] processes = Process.GetProcessesByName(name);
                foreach (Process process in processes) process.Dispose();
                if (processes.Length != 0) throw new InvalidOperationException("Fermez normalement la session SheepDogVR en cours.");
            }
        }

        internal static string SourceKey(string source) {
            string games = Path.Combine(source, "Levels");
            string[] scenes = new[] { "Wheel", "Scene", "Intro", "Fend", "Ending" }
                .Concat(Enumerable.Range(0, 18).Select(index => "Lvl-" + index.ToString("00"))).ToArray();
            var signature = new StringBuilder();
            foreach (string scene in scenes) {
                foreach (string extension in new[] { ".DAV", ".WAR" }) {
                    string relative = Path.Combine(scene, scene + extension);
                    string path = Path.Combine(games, relative);
                    if (!File.Exists(path)) throw new FileNotFoundException("Donnée PC manquante dans Levels\\" + relative);
                    if (extension == ".DAV") {
                        using (var stream = new BinaryReader(File.OpenRead(path))) {
                            if (Encoding.ASCII.GetString(stream.ReadBytes(4)) != "VDX7" || stream.BaseStream.Length < 64)
                                throw new InvalidDataException("Archive PC VDX7 non reconnue dans Levels\\" + relative);
                        }
                    } else if (new FileInfo(path).Length < 64) {
                        throw new InvalidDataException("Maillage illisible dans Levels\\" + relative);
                    }
                    signature.Append(relative).Append(' ').AppendLine(Files.Sha256(path));
                }
            }
            using (var sha = SHA256.Create())
                return Files.Hex(sha.ComputeHash(Encoding.ASCII.GetBytes(signature.ToString())));
        }

        internal string PackFor(string sourceKey, int schema, string method) {
            // The CPU preview format has not changed. Its existing packs can still be selected explicitly.
            string directoryMethod = method == CpuPack ? "cpu" : method;
            return Path.Combine(Packs, "upscale-v" + schema + "-" + directoryMethod + "-" + sourceKey);
        }

        internal static bool PackReady(string pack, int schema, string method, string sourceKey) {
            string manifest = Path.Combine(pack, "pack.json");
            if (!File.Exists(manifest) || !Directory.Exists(Path.Combine(pack, "retexture"))) return false;
            try {
                var fields = Files.Json.Deserialize<Dictionary<string, object>>(File.ReadAllText(manifest));
                object kind, key;
                return fields != null && fields.ContainsKey("schema") && Convert.ToInt32(fields["schema"]) == schema &&
                    fields.TryGetValue("method", out kind) && (kind as string) == method &&
                    (fields.TryGetValue("source_key", out key) ? (key as string) == sourceKey : method == CpuPack);
            } catch (Exception error) when (error is IOException || error is ArgumentException || error is InvalidOperationException || error is FormatException || error is OverflowException) {
                return false;
            }
        }

        internal static void RequireBundledAnime(string app) {
            string runtime = Path.Combine(app, @"runtime\anime");
            foreach (string file in new[] { "realesrgan-ncnn-vulkan.exe", "vcomp140.dll",
                @"models\realesrgan-x4plus-anime.param", @"models\realesrgan-x4plus-anime.bin" }) {
                if (!File.Exists(Path.Combine(runtime, file)))
                    throw new FileNotFoundException("Le module Anime intégré est incomplet. Réextrayez le ZIP complet. Fichier manquant : " + file + ". Le mode Originales reste disponible.");
            }
        }

        internal void Import(string source) {
            CheckGameIsClosed();
            if (!File.Exists(Path.Combine(source, "Progress.dat")))
                throw new FileNotFoundException("Progress.dat absent du dossier sélectionné.");
            if (Directory.Exists(Profile) || File.Exists(Profile))
                throw new InvalidOperationException("Un profil existe déjà. L'import est réservé à un nouveau profil.");
            string stage = Path.Combine(Root, "import-" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(stage);
            foreach (string name in new[] { "Progress.dat", "CfgGame.dat", "Config.dat", "VrOptions.dat", "_app.dat" }) {
                string path = Path.Combine(source, name);
                if (!File.Exists(path)) continue;
                string target = Path.Combine(stage, name);
                File.Copy(path, target);
                if (Files.Sha256(path) != Files.Sha256(target)) throw new IOException("La source a changé pendant l'import.");
            }
            Directory.Move(stage, Profile);
        }

        internal string NewLogDirectory() {
            string path = Path.Combine(Logs, DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N").Substring(0, 8));
            Directory.CreateDirectory(path);
            return path;
        }

        internal static string ResolveOpenXr(string explicitPath) {
            if (!String.IsNullOrWhiteSpace(explicitPath)) {
                if (File.Exists(explicitPath)) return Path.GetFullPath(explicitPath);
                throw new FileNotFoundException("Le chemin du chargeur OpenXR mémorisé n'existe plus.");
            }
            string runtime = Environment.GetEnvironmentVariable("XR_RUNTIME_JSON");
            if (String.IsNullOrWhiteSpace(runtime)) {
                using (var key = Registry.LocalMachine.OpenSubKey(@"SOFTWARE\Khronos\OpenXR\1"))
                    runtime = key == null ? null : key.GetValue("ActiveRuntime") as string;
            }
            if (!String.IsNullOrWhiteSpace(runtime) && Path.IsPathRooted(runtime)) {
                string loader = Path.Combine(Path.GetDirectoryName(runtime), @"bin\win64\openxr_loader.dll");
                if (File.Exists(loader)) return loader;
            }
            throw new FileNotFoundException("Activez SteamVR comme runtime OpenXR ou indiquez son chargeur x64 (openxr_loader.dll). ");
        }

        internal ProcessStartInfo GameStart(string app, string pack, string quality, string logs) {
            string runtime = Path.Combine(app, "runtime");
            var start = ProcessStart(Path.Combine(runtime, "SheepLauncher.exe"), "--standalone-launch", runtime);
            var environment = start.EnvironmentVariables;
            foreach (string key in environment.Keys.Cast<string>().ToArray()) {
                if (key.StartsWith("SDW_", StringComparison.OrdinalIgnoreCase)) environment.Remove(key);
            }
            foreach (string line in File.ReadLines(Path.Combine(runtime, "vr-defaults.txt"))) {
                string[] setting = line.Split(new[] { '=' }, 2);
                environment[setting[0]] = setting[1];
            }
            environment["SDL_OPENXR_LIBRARY"] = ResolveOpenXr(Preferences.OpenXrLoader);
            environment["SDW_GAME_DIR"] = Preferences.GameDirectory;
            environment["SDW_SAVE_DIR"] = Profile;
            environment["SDW_VR_RESUME_PATH"] = Path.Combine(logs, "resume.dat");
            environment["SDW_DIAGNOSTIC_DIR"] = logs;
            environment["SDW_VR_CHEAT_SAM_NEUTRALIZED"] = "0";
            if (pack != null) environment["SDW_VR_HD_PACK_DIR"] = pack;
            if (quality != null) environment["SDW_VR_INITIAL_TEXTURE_QUALITY"] = quality;
            return start;
        }

        internal static ProcessStartInfo ProcessStart(string exe, string arguments, string directory) {
            return new ProcessStartInfo(exe, arguments) {
                WorkingDirectory = directory, UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardOutput = true, RedirectStandardError = true
            };
        }

        internal static int RunLogged(ProcessStartInfo settings, string log, Action<string> message) {
            using (var output = new StreamWriter(log))
            using (var process = new Process { StartInfo = settings }) {
                var sync = new object();
                DataReceivedEventHandler receive = (sender, args) => {
                    if (args.Data == null) return;
                    lock (sync) { output.WriteLine(args.Data); output.Flush(); }
                    if (message != null) message(args.Data);
                };
                process.OutputDataReceived += receive;
                process.ErrorDataReceived += receive;
                if (!process.Start()) throw new IOException("Le processus n'a pas démarré.");
                process.BeginOutputReadLine();
                process.BeginErrorReadLine();
                process.WaitForExit();
                return process.ExitCode;
            }
        }
    }
}
