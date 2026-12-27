using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace SheepDogVR {
    internal static class Program {
        [STAThread]
        private static void Main(string[] args) {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try {
                string app = AppDomain.CurrentDomain.BaseDirectory.TrimEnd(Path.DirectorySeparatorChar);
                string install = args.Length == 2 && args[0] == "--managed" ? Path.GetFullPath(args[1]) : app;
                var releases = new Releases(install);
                string recovery = null;
                if (app == install && (Control.ModifierKeys & Keys.Shift) == 0) {
                    try {
                        string active = releases.State().Active;
                        if (active != "base") {
                            string directory = releases.DirectoryFor(active);
                            Releases.VerifyFiles(directory, true);
                            Process.Start(new ProcessStartInfo(Path.Combine(directory, "SheepDogVR.exe"), "--managed " + Files.Quote(install)) {
                                WorkingDirectory = directory, UseShellExecute = false
                            });
                            return;
                        }
                    } catch (Exception error) {
                        recovery = "Retour à l'installation de base. " + error.Message;
                    }
                }
                string profile = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "SheepDogVR", "windows-test");
                using (var mutex = new Mutex(false, @"Local\SheepDogVR.Standalone." + Environment.UserName)) {
                    bool locked;
                    try { locked = mutex.WaitOne(0); } catch (AbandonedMutexException) { locked = true; }
                    if (!locked) throw new InvalidOperationException("Une fenêtre SheepDogVR est déjà ouverte.");
                    try { Application.Run(new MainForm(app, install, new LocalGame(profile), releases, recovery)); }
                    finally { mutex.ReleaseMutex(); }
                }
            } catch (Exception error) {
                MessageBox.Show(error.Message, "SheepDogVR", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }
    }

    internal sealed class MainForm : Form {
        private readonly string app;
        private readonly string install;
        private readonly LocalGame local;
        private readonly Releases releases;
        private readonly PackageInfo package;
        private readonly Label gamePath = new Label { Dock = DockStyle.Fill, AutoEllipsis = true, TextAlign = ContentAlignment.MiddleLeft };
        private readonly Label loaderPath = new Label { Dock = DockStyle.Fill, AutoEllipsis = true, TextAlign = ContentAlignment.MiddleLeft };
        private readonly Label version = new Label { AutoSize = true };
        private readonly Label status = new Label { AutoSize = false, Dock = DockStyle.Fill, Height = 50 };
        private readonly ProgressBar progress = new ProgressBar { Dock = DockStyle.Fill };
        private readonly ComboBox quality = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 260 };
        private readonly ComboBox packMethod = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 260 };
        private static readonly string[] PackMethods = { LocalGame.AnimePack, LocalGame.ReferencePack, LocalGame.CpuPack };
        private readonly TextBox repository = new TextBox { Dock = DockStyle.Fill };
        private readonly TabControl tabs = new TabControl { Dock = DockStyle.Fill };
        private readonly Bitmap cover;
        private readonly Icon appIcon;
        private readonly Button stop = new Button { Text = "Interrompre la génération", AutoSize = true, Enabled = false };
        private bool busy;
        private string stopPath;

        internal MainForm(string app, string install, LocalGame local, Releases releases, string recovery) {
            this.app = app;
            this.install = install;
            this.local = local;
            this.releases = releases;
            package = Releases.PackageAt(app);
            Text = "SheepDogVR";
            appIcon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            Icon = appIcon;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(910, 540);
            MinimumSize = new Size(810, 480);
            Font = new Font("Segoe UI", 10f);
            BackColor = Color.FromArgb(245, 247, 251);
            var shell = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(18), ColumnCount = 2, RowCount = 5 };
            shell.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 76));
            shell.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 24));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute, 48));
            shell.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute, 52));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute, 13));
            shell.RowStyles.Add(new RowStyle(SizeType.Absolute, 40));
            var heading = new Label { Text = "SheepDogVR", Font = new Font("Segoe UI", 23f, FontStyle.Bold), Dock = DockStyle.Fill };
            shell.Controls.Add(heading, 0, 0);
            shell.SetColumnSpan(heading, 2);
            shell.Controls.Add(tabs, 0, 1);
            var preview = new PictureBox { Dock = DockStyle.Fill, SizeMode = PictureBoxSizeMode.Zoom, Margin = new Padding(12, 3, 0, 3) };
            using (var stream = typeof(MainForm).Assembly.GetManifestResourceStream("SheepDogVR.cover")) {
                if (stream != null) {
                    using (var source = Image.FromStream(stream)) cover = new Bitmap(source);
                    preview.Image = cover;
                }
            }
            shell.Controls.Add(preview, 1, 1);
            shell.Controls.Add(status, 0, 2);
            shell.SetColumnSpan(status, 2);
            shell.Controls.Add(progress, 0, 3);
            shell.SetColumnSpan(progress, 2);
            var footer = new FlowLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(0, 4, 0, 0) };
            stop.Click += (sender, args) => {
                try { File.WriteAllText(stopPath, "annulation"); stop.Enabled = false; status.Text = "Interruption demandée. Fin de l’étape en cours…"; }
                catch (Exception error) { ShowError(error); }
            };
            footer.Controls.Add(stop);
            footer.Controls.Add(ButtonFor("Journaux", () => OpenFolder(local.Logs)));
#if CLASSIC_PACKS
            foreach (var category in new[] { "textures", "audio", "enhanced" })
                Directory.CreateDirectory(Path.Combine(local.Packs, category));
#endif
            footer.Controls.Add(ButtonFor("Packs locaux", () => OpenFolder(local.Packs)));
            shell.Controls.Add(footer, 0, 4);
            shell.SetColumnSpan(footer, 2);
            Controls.Add(shell);
            BuildGameTab();
            BuildSettingsTab();
            BuildUpdateTab();
            RefreshPaths();
            status.Text = recovery ?? (String.IsNullOrWhiteSpace(local.Preferences.GameDirectory) ?
                "Sélectionnez le dossier contenant Levels pour vérifier votre copie PC." : "Choisissez une qualité ou lancez votre partie.");
            FormClosing += (sender, args) => { if (busy) { args.Cancel = true; System.Media.SystemSounds.Beep.Play(); } };
        }

        protected override void Dispose(bool disposing) {
            base.Dispose(disposing);
            if (disposing) {
                if (cover != null) cover.Dispose();
                if (appIcon != null) appIcon.Dispose();
            }
        }

        private void BuildGameTab() {
            var panel = Tab("Jouer");
            AddText(panel, "Source PC", "Dossier du jeu ou lecteur d’un ISO PC monté dans Windows. Les images PS1/CUE ne sont pas prises en charge ici.");
            AddRow(panel, gamePath, ButtonFor("Choisir le dossier…", ChooseSource));
            AddText(panel, "Qualité des textures", "Le réglage du lanceur s’applique au prochain lancement. Originales est le choix initial du jeu.");
            quality.Items.AddRange(new[] { "Selon les Options VR", "Originales", "Upscalées" });
            quality.SelectedIndex = 0;
            AddRow(panel, quality);
            AddText(panel, "Pack utilisé en mode Upscalées", "Anime suit la recette HD-v0.1 avec le module intégré et un GPU Vulkan. L’aperçu CPU interpole les textures.");
            packMethod.Items.AddRange(new[] { "Anime ×4 · recette HD-v0.1", "HD-v0.1 validé · import local", "Aperçu CPU · interpolation ×4" });
            packMethod.SelectedIndex = Math.Max(0, Array.IndexOf(PackMethods, local.Preferences.TexturePackMethod));
            var prepare = ButtonFor("Préparer le pack…", Generate);
            packMethod.SelectedIndexChanged += (sender, args) => {
                try {
                    local.Preferences.TexturePackMethod = SelectedPackMethod;
                    local.SavePreferences();
                    status.Text = "Pack sélectionné pour le prochain lancement : " + packMethod.Text;
                } catch (Exception error) { ShowError(error); }
            };
            AddRow(panel, packMethod, prepare);
            AddRow(panel, ButtonFor("Lancer en VR", Launch));
        }

        private void BuildSettingsTab() {
            var panel = Tab("Installation et sauvegardes");
            AddText(panel, "OpenXR", "SteamVR peut fournir automatiquement le chargeur x64. Choisissez son fichier si nécessaire.");
            AddRow(panel, loaderPath, ButtonFor("Choisir…", ChooseLoader), ButtonFor("Automatique", () => {
                local.Preferences.OpenXrLoader = null; local.SavePreferences(); RefreshPaths();
            }));
            AddText(panel, "Sauvegardes et préférences", local.Profile);
            AddRow(panel, ButtonFor("Importer un profil…", ImportProfile), ButtonFor("Ouvrir le dossier", () => OpenFolder(local.Root)));
            AddRow(panel, ButtonFor("Créer un raccourci dans Démarrer", CreateShortcut));
        }

        private void BuildUpdateTab() {
            var panel = Tab("Mises à jour");
            version.Text = "Version installée " + package.Version + " · " + package.Channel;
            AddRow(panel, version);
            AddText(panel, "Canal stable Windows x64", "Vérification manuelle via HTTPS. Maintenez Maj au démarrage pour ouvrir la version de base.");
            repository.Text = Releases.Official;
            repository.ReadOnly = true;
            AddRow(panel, repository);
            AddRow(panel, ButtonFor("Vérifier les mises à jour", CheckUpdates), ButtonFor("Restaurer la version précédente", Restore));
        }

        private TableLayoutPanel Tab(string name) {
            var tab = new TabPage(name) { BackColor = Color.White };
            var panel = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(12), ColumnCount = 1, AutoScroll = true };
            panel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            tab.Controls.Add(panel);
            tabs.TabPages.Add(tab);
            return panel;
        }

        private static void AddText(TableLayoutPanel panel, string title, string body) {
            var label = new Label { AutoSize = true, Text = title, Font = new Font(panel.Font, FontStyle.Bold) };
            var hint = new Label { AutoSize = true, Text = body, MaximumSize = new Size(520, 0) };
            AddRow(panel, label);
            AddRow(panel, hint);
        }

        private static void AddRow(TableLayoutPanel panel, params Control[] children) {
            var row = new TableLayoutPanel { AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Dock = DockStyle.Fill, ColumnCount = children.Length };
            row.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            for (int index = 1; index < children.Length; index++) row.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            foreach (Control child in children) row.Controls.Add(child);
            panel.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            panel.Controls.Add(row, 0, panel.RowCount++);
        }

        private Button ButtonFor(string text, Action action) {
            var button = new Button { Text = text, AutoSize = true, MinimumSize = new Size(0, 30) };
            button.Click += (sender, args) => { try { action(); } catch (Exception error) { ShowError(error); } };
            return button;
        }

        private static void OpenFolder(string folder) {
            Process.Start(new ProcessStartInfo(folder) { UseShellExecute = true });
        }

        private void ShowError(Exception error) {
            status.Text = error.Message;
            MessageBox.Show(this, error.Message, "SheepDogVR", MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }

        private bool Confirm(string question) {
            return MessageBox.Show(this, question, "SheepDogVR", MessageBoxButtons.YesNo, MessageBoxIcon.Question,
                MessageBoxDefaultButton.Button2) == DialogResult.Yes;
        }

        private async Task Operate(Func<Task> action) {
            busy = true;
            tabs.Enabled = false;
            try { await action(); }
            catch (Exception error) { ShowError(error); }
            finally {
                progress.Value = 0;
                stop.Enabled = false;
                stopPath = null;
                tabs.Enabled = true;
                busy = false;
            }
        }

        private void RefreshPaths() {
            gamePath.Text = local.Preferences.GameDirectory ?? "Aucune copie sélectionnée";
            loaderPath.Text = local.Preferences.OpenXrLoader ?? "Détection automatique";
        }

        private string SelectFolder(string description) {
            using (var picker = new FolderBrowserDialog { Description = description, ShowNewFolderButton = false })
                return picker.ShowDialog(this) == DialogResult.OK ? picker.SelectedPath : null;
        }

        private async void ChooseSource() {
            string path = SelectFolder("Choisissez la racine du jeu PC, celle qui contient Levels.");
            if (path == null) return;
            await Operate(async () => {
                status.Text = "Vérification des archives PC…";
                string key = await Task.Run(() => LocalGame.SourceKey(path));
                local.Preferences.GameDirectory = path;
                local.SavePreferences();
                RefreshPaths();
                status.Text = LocalGame.PackReady(local.PackFor(key, package.PackSchema, SelectedPackMethod), package.PackSchema, SelectedPackMethod, key) ?
                    "Copie PC reconnue. Le pack sélectionné est prêt." : "Copie PC reconnue. Vous pouvez jouer en Originales dès maintenant.";
            });
        }

        private void ChooseLoader() {
            using (var picker = new OpenFileDialog { Filter = "Chargeur x64 OpenXR|openxr_loader.dll", CheckFileExists = true }) {
                if (picker.ShowDialog(this) != DialogResult.OK) return;
                local.Preferences.OpenXrLoader = picker.FileName;
                local.SavePreferences();
                RefreshPaths();
            }
        }

        private void ImportProfile() {
            string source = SelectFolder("Choisissez le dossier contenant Progress.dat de l’ancien profil.");
            if (source == null || !Confirm("Copier les trois slots et les préférences dans le nouveau profil SheepDogVR ? Le profil source sera conservé.")) return;
            local.Import(source);
            status.Text = "Progression et préférences importées.";
        }

        private void CreateShortcut() {
            string programs = Environment.GetFolderPath(Environment.SpecialFolder.Programs);
            WriteShortcut(install, Path.Combine(programs, "SheepDogVR.lnk"));
            status.Text = "Raccourci SheepDogVR ajouté au menu Démarrer.";
        }

        internal static void WriteShortcut(string install, string path) {
            dynamic shell = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
            dynamic shortcut = shell.CreateShortcut(path);
            shortcut.TargetPath = Path.Combine(install, "SheepDogVR.exe");
            shortcut.WorkingDirectory = install;
            shortcut.IconLocation = shortcut.TargetPath + ",0";
            shortcut.Save();
        }

        private string GamePath() {
            if (String.IsNullOrWhiteSpace(local.Preferences.GameDirectory))
                throw new InvalidOperationException("Choisissez d'abord le dossier de votre jeu PC.");
            return local.Preferences.GameDirectory;
        }

        private string SelectedPackMethod { get { return PackMethods[packMethod.SelectedIndex]; } }

        private void UpscaleProgress(string line) {
            var match = Regex.Match(line, @"^PROGRESS (\d+) (\d+) (.+)$");
            if (!match.Success || IsDisposed) return;
            BeginInvoke(new Action(() => {
                if (!busy || !stop.Enabled) return;
                status.Text = match.Groups[3].Value;
                progress.Value = Math.Min(100, Int32.Parse(match.Groups[1].Value) * 100 / Int32.Parse(match.Groups[2].Value));
            }));
        }

        private async void Generate() {
            await Operate(async () => {
                LocalGame.CheckGameIsClosed();
                string source = GamePath();
                status.Text = "Vérification de la copie PC et recherche d’un pack local…";
                string key = await Task.Run(() => LocalGame.SourceKey(source));
                string method = SelectedPackMethod;
                string pack = local.PackFor(key, package.PackSchema, method);
                if (LocalGame.PackReady(pack, package.PackSchema, method, key)) {
                    quality.SelectedIndex = 2;
                    status.Text = "Pack prêt. Upscalées utilisera « " + packMethod.Text + " » au prochain lancement.";
                    return;
                }
                if (Directory.Exists(pack)) throw new IOException("Un pack local incompatible occupe déjà le dossier " + pack + ". Déplacez-le avant de régénérer.");

                string option = "";
                if (method == LocalGame.AnimePack) {
                    LocalGame.RequireBundledAnime(app);
                    option = " --anime";
                } else if (method == LocalGame.ReferencePack) {
                    string reference = SelectFolder("Choisissez la racine du pack HD-v0.1 existant, celle qui contient retexture.");
                    if (reference == null) { status.Text = "Import HD-v0.1 reporté."; return; }
                    option = " --reference " + Files.Quote(reference);
                }
                string logs = local.NewLogDirectory();
                stopPath = Path.Combine(logs, "stop");
                string python = Path.Combine(app, @"runtime\python\python.exe");
                string script = Path.Combine(app, @"runtime\upscale\upscale.py");
                string arguments = String.Join(" ", new[] { script, source, pack, stopPath, key }.Select(Files.Quote)) + option;
                var settings = LocalGame.ProcessStart(python, "-I -B -u " + arguments, logs);
                stop.Enabled = true;
                status.Text = "Préparation : " + packMethod.Text;
                string log = Path.Combine(logs, "upscale.log");
                int exit = await Task.Run(() => LocalGame.RunLogged(settings, log, UpscaleProgress));
                if (exit == 2) { status.Text = "Génération interrompue. Le prochain essai repartira du début."; return; }
                if (exit != 0 || !LocalGame.PackReady(pack, package.PackSchema, method, key)) {
                    string detail = File.ReadLines(log).LastOrDefault(line => !String.IsNullOrWhiteSpace(line));
                    throw new IOException("Génération échouée. " + detail + "\nVous pouvez continuer en Originales.\nJournal : " + log);
                }
                quality.SelectedIndex = 2;
                status.Text = "Pack prêt. Upscalées utilisera « " + packMethod.Text + " » au prochain lancement.";
            });
        }

#if CLASSIC_PACKS
        private sealed class PackChoice {
            public string state { get; set; }
            public string path { get; set; }
        }
        private sealed class Catalogue {
            public PackChoice textures { get; set; }
            public PackChoice audio { get; set; }
            public string source_key { get; set; }
        }
        private Catalogue ResolvePacks(string source, string key, string log) {
            var runtime = Path.Combine(app, "runtime");
            var result = Path.Combine(log, "packs.json");
            var script = Path.Combine(runtime, @"upscale\catalog.py");
            var check = LocalGame.ProcessStart(Path.Combine(runtime, @"python\python.exe"),
                "-I -B " + Files.Quote(script) + " resolve --target pcvr --root " + Files.Quote(local.Packs) +
                " --game " + Files.Quote(source) + " --out " + Files.Quote(result), runtime);
            if (LocalGame.RunLogged(check, Path.Combine(log, "packs.log"), null) == 0) {
                var data = Files.Json.Deserialize<Catalogue>(File.ReadAllText(result));
                if (data.source_key == key && data.audio != null && data.textures != null) return data;
            }
            return new Catalogue { audio = new PackChoice { state = "invalid" },
                                   textures = new PackChoice { state = "invalid" } };
        }
#endif

        private async void Launch() {
            await Operate(async () => {
                LocalGame.CheckGameIsClosed();
                status.Text = "Vérification de la copie PC et d’OpenXR…";
                string key = await Task.Run(() => LocalGame.SourceKey(GamePath()));
                string method = SelectedPackMethod;
                string pack = local.PackFor(key, package.PackSchema, method);
                bool available = LocalGame.PackReady(pack, package.PackSchema, method, key);
                string selected = quality.SelectedIndex == 0 ? null : quality.SelectedIndex == 1 ? "0" : "1";
                string log = local.NewLogDirectory();
#if CLASSIC_PACKS
                string source = GamePath();
                var catalog = await Task.Run(() => ResolvePacks(source, key, log));
                if (catalog.textures.state != "absent") {
                    pack = catalog.textures.path;
                    available = catalog.textures.state == "ready";
                }
                // A missing extension must not change saved HD preferences.
                if (!available && selected == "1") selected = null;
#else
                if (selected == "1" && !available) throw new IOException("Préparez le pack sélectionné ou choisissez Originales.");
#endif
                var start = local.GameStart(app, available ? pack : null, selected, log);
#if CLASSIC_PACKS
                if (catalog.audio.state != "absent")
                    start.EnvironmentVariables["SDW_VR_AUDIO_DIR"] = catalog.audio.state == "ready"
                        ? catalog.audio.path : Path.Combine(log, "no-audio");
#endif
                File.WriteAllLines(Path.Combine(log, "texture-selection.log"), new[] {
                    "Selection du lanceur: " + quality.Text, "Methode du pack: " + method,
                    "Dossier du pack fourni au moteur: " + (available ? pack : "aucun"),
                    "Le journal du moteur indique le choix actif (hdActive) et chaque atlas charge (texture override)."
                });
                Directory.CreateDirectory(local.Profile);
                status.Text = selected == "0" || !available ? "Jeu VR en cours avec les textures originales…" :
                    "Jeu VR en cours · pack disponible : " + packMethod.Text;
                int result = await Task.Run(() => LocalGame.RunLogged(start, Path.Combine(log, "launcher.log"), null));
                if (result != 0) throw new IOException("Le moteur a signalé un échec. Consultez les journaux dans " + log);
                quality.SelectedIndex = 0;
                status.Text = "Session terminée. Progression et préférences conservées dans le profil.";
            });
        }

        private async void CheckUpdates() {
            await Operate(async () => {
                version.Text = "Version installée " + package.Version;
                status.Text = "Recherche des versions compatibles…";
                Release release;
                try { release = await Task.Run(() => Releases.Check(Releases.Official)); }
                catch (Exception e) {
                    status.Text = "Vérification impossible. Jeu disponible hors ligne.";
                    ShowError(new IOException("Mise à jour indisponible. Vous pouvez jouer hors ligne. " + e.Message));
                    return;
                }
                version.Text = "Version installée " + package.Version + " · disponible v" + release.Version;
                if (release.Version <= Releases.VersionNumber(package.Version)) { status.Text = "Votre version est à jour."; return; }
                if (release.Download == null) { status.Text = "Aucun paquet Windows vérifiable dans cette Release."; return; }
                if (!Confirm("Télécharger et installer SheepDogVR v" + release.Version + " ? Les profils et packs locaux resteront à leur emplacement actuel.")) {
                    status.Text = "Mise à jour reportée.";
                    return;
                }
                status.Text = "Téléchargement, vérification et préparation de la mise à jour…";
                progress.Maximum = 100;
                IProgress<int> download = new Progress<int>(value => {
                    if (!busy || IsDisposed) return;
                    progress.Value = value;
                    status.Text = value == 100 ? "Contrôle du paquet téléchargé…" : "Téléchargement " + value + " %";
                });
                PackageInfo next;
                try { next = await Task.Run(() => releases.DownloadAndInstall(release, download.Report)); }
                catch (Exception e) {
                    throw new IOException("Installation interrompue. La version active est conservée. " + e.Message, e);
                }
                version.Text = "Version installée " + package.Version + " · prochain lancement " + next.Version;
                status.Text = "Version " + next.Version + " prête. Fermez puis rouvrez SheepDogVR." +
                    (next.PackSchema == package.PackSchema ? "" : " Le format du pack change. Choisissez de régénérer le pack ou de jouer en Originales.");
            });
        }

        private void Restore() {
            LocalGame.CheckGameIsClosed();
            if (!Confirm("Rétablir la version précédente de l’application au prochain lancement ?")) return;
            releases.Rollback();
            status.Text = "Version précédente sélectionnée. Fermez puis rouvrez SheepDogVR.";
        }
    }
}
