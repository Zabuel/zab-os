// Zab-OS Coffre : choisir les identifiants a emporter, en ajouter, et envoyer le coffre chiffre au Cardputer.
// Le chiffrement, la fusion et le transfert restent dans tools/vault_import.py : cette fenetre le pilote.
// C# 5 : le compilateur livre avec Windows n'en comprend pas davantage (voir build.cmd)
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Management;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;

class Entry {
    public int Id;
    public string Name, User, Url, State;
    public bool Totp, Checked;
}

class Vault {
    const string Title = "Zab-OS Coffre";
    const int Most = 1000;
    static readonly string[] Keys = { "name", "user", "password", "totp", "url" };
    static readonly string[] Filters = { "Toutes", "Avec 2FA", "Nouvelles", "Modifiées", "Ajoutées à la main" };

    readonly Window window;
    readonly Process service;
    readonly JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
    List<Entry> entries = new List<Entry>();
    bool cardRead, busy;
    int removed, selected, filter;

    T Find<T>(string name) where T : class { return window.FindName(name) as T; }

    static Brush Paint(string color) { return (Brush)new BrushConverter().ConvertFromString(color); }

    static TextBlock Text(string text, string color, double size) {
        return new TextBlock { Text = text, Foreground = Paint(color), FontSize = size, TextTrimming = TextTrimming.CharacterEllipsis };
    }

    // ------------------------------------------------------------ le service Python

    // Le dossier zab-os : celui de l'executable ou l'un de ses parents
    static string FindRoot() {
        for (var d = new DirectoryInfo(AppDomain.CurrentDomain.BaseDirectory); d != null; d = d.Parent) {
            if (File.Exists(Path.Combine(d.FullName, "tools", "vault_import.py"))) return d.FullName;
        }
        throw new Exception("Dossier zab-os introuvable : placez l'application dans zab-os\\coffre.");
    }

    // Le Python du PC (il a « cryptography ») : le lanceur « py », sinon « python »
    static Process Start(string root) {
        var script = "\"" + Path.Combine(root, "tools", "vault_import.py") + "\" --serve";
        foreach (var command in new[] { "py", "python" }) {
            var start = new ProcessStartInfo(command, script) {
                WorkingDirectory = root, UseShellExecute = false, CreateNoWindow = true,
                RedirectStandardInput = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 };
            start.EnvironmentVariables["PYTHONUTF8"] = "1";
            start.EnvironmentVariables["PYTHONDONTWRITEBYTECODE"] = "1";
            try { return Process.Start(start); } catch (System.ComponentModel.Win32Exception) { }
        }
        throw new Exception("Python est introuvable.");
    }

    // Une demande, une reponse, par les tubes : rien ne passe par un fichier
    Dictionary<string, object> Exchange(Dictionary<string, object> request) {
        var bytes = Encoding.UTF8.GetBytes(json.Serialize(request) + "\n");
        service.StandardInput.BaseStream.Write(bytes, 0, bytes.Length);
        service.StandardInput.BaseStream.Flush();
        var line = service.StandardOutput.ReadLine();
        if (line == null) throw new Exception("Le service s'est arrêté. Il faut Python avec le paquet « cryptography » :\npip install cryptography");
        return (Dictionary<string, object>)json.DeserializeObject(line);
    }

    static Dictionary<string, object> Request(string op, params object[] values) {
        var request = new Dictionary<string, object> { { "op", op } };
        for (int i = 0; i < values.Length; i += 2) request[(string)values[i]] = values[i + 1];
        return request;
    }

    // Le cable est lent : le service repond a cote de la fenetre, boutons bloques
    async Task<Dictionary<string, object>> Ask(Dictionary<string, object> request, string message) {
        Lock(true, message);
        try {
            var answer = await Task.Run(() => Exchange(request));
            Show((Dictionary<string, object>)answer["view"]);
            return answer;
        } finally { Lock(false, Most + " au plus dans le coffre"); }
    }

    void Lock(bool on, string message) {
        busy = on;
        foreach (var name in new[] { "Actions", "Checks", "Rows" }) Find<FrameworkElement>(name).IsEnabled = !on;
        Find<ProgressBar>("Busy").Visibility = on ? Visibility.Visible : Visibility.Collapsed;
        Find<TextBlock>("Status").Text = message;
    }

    void Say(string message) { MessageBox.Show(window, message, Title); }

    bool Confirm(string question) {
        return MessageBox.Show(window, question, Title, MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) == MessageBoxResult.Yes;
    }

    // Faux (et le message est montre) si le service a refuse
    bool Fine(Dictionary<string, object> answer) {
        if (!answer.ContainsKey("error")) return true;
        Say((string)answer["error"]);
        return false;
    }

    // Tout geste passe par ici : une panne du service est dite au lieu de fermer la fenetre
    async void Do(Func<Task> action) {
        if (busy) return;
        try { await action(); } catch (Exception error) { Say(error.Message); }
    }

    // ------------------------------------------------------------ la liste

    void Show(Dictionary<string, object> view) {
        cardRead = (bool)view["card_read"];
        removed = (int)view["removed"];
        entries = ((IEnumerable)view["rows"]).Cast<Dictionary<string, object>>().Select(r => new Entry {
            Id = (int)r["id"], Name = (string)r["name"], User = (string)r["user"], Url = (string)r["url"], State = (string)r["state"],
            Totp = (bool)r["totp"], Checked = (bool)r["checked"] }).ToList();
        Draw();
    }

    static bool In(Entry e, int which) {
        if (which == 1) return e.Totp;
        if (which == 2) return e.State == "nouveau";
        if (which == 3) return e.State == "modifié" || e.State == "modifié à la main";
        if (which == 4) return e.State == "ajouté à la main";
        return true;
    }

    List<Entry> Visible() {
        var wanted = Find<TextBox>("Search").Text.Trim().ToLower();
        return entries.Where(e => In(e, filter) && (wanted == "" || (e.Name + " " + e.User + " " + e.Url).ToLower().Contains(wanted))).ToList();
    }

    void Draw() {
        var filters = Find<StackPanel>("Filters");
        filters.Children.Clear();
        for (int i = 0; i < Filters.Length; i++) {
            int which = i, count = entries.Count(e => In(e, which));
            var button = new Button { Content = Filters[i] + (count > 0 ? "  (" + count + ")" : ""), FontWeight = FontWeights.Normal,
                Background = Paint(i == filter ? "#2B3A4A" : "#00000000"), Foreground = Paint(i == filter ? "#3FD7E8" : "#E8E8EA"),
                HorizontalContentAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 0, 0, 3) };
            button.Click += (s, e) => { filter = which; Draw(); };
            filters.Children.Add(button);
        }
        var rows = Find<StackPanel>("Rows");
        rows.Children.Clear();
        foreach (var entry in Visible()) rows.Children.Add(Card(entry));
        if (entries.Count == 0) {
            var empty = Text("Lisez le coffre du Cardputer, ouvrez un export Bitwarden ou ajoutez une entrée.", "#6F7480", 13);
            empty.TextWrapping = TextWrapping.Wrap;
            empty.Margin = new Thickness(4, 12, 4, 0);
            rows.Children.Add(empty);
        }
        int kept = entries.Count(e => e.Checked);
        Find<TextBlock>("Count").Text = kept + " entrée(s) cochée(s) sur " + entries.Count;
        Find<Border>("Gauge").Width = kept == 0 ? 0 : Math.Max(8, 260.0 * Math.Min(kept, Most) / Most);
    }

    Border Card(Entry entry) {
        var grid = new Grid();
        foreach (var width in new[] { new GridLength(32), new GridLength(1, GridUnitType.Star), new GridLength(1, GridUnitType.Star), new GridLength(1, GridUnitType.Star), new GridLength(50), new GridLength(135) })
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = width });
        var box = new Border { Width = 16, Height = 16, CornerRadius = new CornerRadius(4), HorizontalAlignment = HorizontalAlignment.Left,
            Background = Paint(entry.Checked ? "#3FD7E8" : "#00000000"), BorderBrush = Paint(entry.Checked ? "#3FD7E8" : "#5A6070"),
            BorderThickness = new Thickness(1), Cursor = Cursors.Hand };
        if (entry.Checked) box.Child = new TextBlock { Text = "✓", Foreground = Paint("#06222A"), FontSize = 11, FontWeight = FontWeights.Bold,
            HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, -2, 0, 0) };
        box.MouseLeftButtonDown += (s, e) => {
            e.Handled = true;
            Do(async () => Fine(await Ask(Request("check", "ids", new[] { entry.Id }, "value", !entry.Checked), "")));
        };
        var name = Text(entry.Name, "#E8E8EA", 13);
        name.FontWeight = FontWeights.SemiBold;
        var user = Text(entry.User, "#A4A8B2", 13);
        user.Margin = new Thickness(8, 0, 8, 0);
        // Le site seul : l'adresse entiere est dans la bulle
        var url = Text(Site(entry.Url), "#8AB4F8", 12);
        url.Margin = new Thickness(0, 0, 8, 0);
        if (entry.Url != "") url.ToolTip = entry.Url;
        var state = Text(entry.State, entry.State == "dans le coffre" ? "#8FD18F" : entry.State == "nouveau" ? "#3FD7E8"
            : entry.State == "coffre seulement" ? "#A4A8B2" : "#FFC861", 12);
        var cells = new UIElement[] { box, name, user, url, entry.Totp ? Chip("2FA") : new Border(), state };
        for (int i = 0; i < cells.Length; i++) { Grid.SetColumn(cells[i], i); grid.Children.Add(cells[i]); }
        bool on = selected == entry.Id;
        var card = new Border { Background = Paint(on ? "#263845" : entry.Checked ? "#1D2B33" : "#1F2229"),
            BorderBrush = Paint(on ? "#FFFFFF" : entry.Checked ? "#3FD7E8" : "#30343D"), BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(8), Padding = new Thickness(12, 8, 12, 8), Margin = new Thickness(0, 0, 0, 5), Child = grid };
        card.MouseLeftButtonDown += (s, e) => {
            selected = entry.Id;
            if (e.ClickCount == 2) Do(() => EditEntry(entry.Id));
            Draw();
        };
        return card;
    }

    static string Site(string url) {
        var site = Regex.Replace(url, "^[a-z]+://(www\\.)?", "", RegexOptions.IgnoreCase);
        int path = site.IndexOfAny(new[] { '/', '?', '#' });
        return path < 0 ? site : site.Substring(0, path);
    }

    static Border Chip(string text) {
        return new Border { Background = Paint("#343946"), CornerRadius = new CornerRadius(9), Padding = new Thickness(7, 1, 7, 2),
            HorizontalAlignment = HorizontalAlignment.Left, Child = Text(text, "#C9CCD4", 10.5) };
    }

    // ------------------------------------------------------------ les boites de saisie

    Window Dialog(string title, UIElement content) {
        var dialog = new Window { Title = title, Owner = window, SizeToContent = SizeToContent.WidthAndHeight, ResizeMode = ResizeMode.NoResize,
            WindowStartupLocation = WindowStartupLocation.CenterOwner, Background = Paint("#1A1D23"), Foreground = Paint("#E8E8EA"),
            FontFamily = window.FontFamily, FontSize = 13, ShowInTaskbar = false, Content = content };
        dialog.Resources = window.Resources;
        return dialog;
    }

    static T Field<T>(T box) where T : Control {
        box.Background = Paint("#12141A");
        box.Foreground = Paint("#FFFFFF");
        box.BorderBrush = Paint("#3A3F4A");
        box.Padding = new Thickness(6, 5, 6, 5);
        box.Width = 360;
        var text = box as TextBox;
        if (text != null) text.CaretBrush = Brushes.White;
        var hidden = box as PasswordBox;
        if (hidden != null) hidden.CaretBrush = Brushes.White;
        return box;
    }

    static Button Confirming(string text) {
        return new Button { Content = text, IsDefault = true, Background = Paint("#3FD7E8"), Foreground = Paint("#06222A"),
            HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 12, 0, 0) };
    }

    // Une phrase ou un mot de passe ; null si on renonce
    string Secret(string prompt) {
        var panel = new StackPanel { Margin = new Thickness(16) };
        panel.Children.Add(new TextBlock { Text = prompt, Margin = new Thickness(0, 0, 0, 8), MaxWidth = 360, TextWrapping = TextWrapping.Wrap });
        var box = Field(new PasswordBox());
        var ok = Confirming("Valider");
        var cancel = new Button { IsCancel = true, Width = 0, Height = 0 };
        panel.Children.Add(box);
        panel.Children.Add(ok);
        panel.Children.Add(cancel);
        var dialog = Dialog(Title, panel);
        ok.Click += (s, e) => dialog.DialogResult = true;
        dialog.Loaded += (s, e) => box.Focus();
        return dialog.ShowDialog() == true ? box.Password : null;
    }

    async Task EditEntry(int? id) {
        var old = Keys.ToDictionary(k => k, k => "");
        if (id != null) {
            var answer = await Ask(Request("get", "id", id.Value), "");
            if (!Fine(answer)) return;
            var found = (Dictionary<string, object>)answer["entry"];
            foreach (var key in Keys) old[key] = (string)found[key];
        }
        var labels = new[] { "Nom", "Identifiant", "Mot de passe", "Secret 2FA (facultatif)", "Adresse (facultative)" };
        var panel = new StackPanel { Margin = new Thickness(16) };
        var read = new Dictionary<string, Func<string>>();
        var reveal = new CheckBox { Content = "Voir le mot de passe", Foreground = Paint("#E8E8EA"), Margin = new Thickness(0, 10, 0, 0) };
        Control first = null;
        for (int i = 0; i < Keys.Length; i++) {
            string key = Keys[i];
            panel.Children.Add(new TextBlock { Text = labels[i], Margin = new Thickness(0, i == 0 ? 0 : 8, 0, 3) });
            var plain = Field(new TextBox { Text = old[key] });
            if (key == "password" || key == "totp") {  // masque, sauf si on demande a voir
                var hidden = Field(new PasswordBox { Password = old[key] });
                plain.Visibility = Visibility.Collapsed;
                reveal.Checked += (s, e) => { plain.Text = hidden.Password; plain.Visibility = Visibility.Visible; hidden.Visibility = Visibility.Collapsed; };
                reveal.Unchecked += (s, e) => { hidden.Password = plain.Text; hidden.Visibility = Visibility.Visible; plain.Visibility = Visibility.Collapsed; };
                panel.Children.Add(hidden);
                read[key] = () => reveal.IsChecked == true ? plain.Text : hidden.Password;
            } else read[key] = () => plain.Text;
            panel.Children.Add(plain);
            if (first == null) first = plain;
        }
        var ok = Confirming("Enregistrer");
        var cancel = new Button { IsCancel = true, Width = 0, Height = 0 };
        panel.Children.Add(reveal);
        panel.Children.Add(ok);
        panel.Children.Add(cancel);
        var dialog = Dialog(id == null ? "Nouvelle entrée" : "Modifier", panel);
        ok.Click += (s, e) => dialog.DialogResult = true;
        dialog.Loaded += (s, e) => first.Focus();
        // Rouverte avec la saisie tant que le service la refuse
        while (dialog.ShowDialog() == true) {
            var entry = Keys.ToDictionary(k => k, k => (object)read[k]());
            if (Fine(await Ask(Request("save", "id", id, "entry", entry), ""))) return;
            dialog.Content = null;
            dialog = Dialog(dialog.Title, panel);  // « ok » ferme toujours la derniere
        }
    }

    // ------------------------------------------------------------ les sources et l'envoi

    async Task ReadCard() {
        if (!Fine(await Ask(Request("card_read"), "Lecture de la carte… (zab-os sur son menu principal)"))) return;
        var phrase = Secret("Phrase secrète du coffre :");
        if (phrase != null) Fine(await Ask(Request("card_open", "passphrase", phrase), "Ouverture du coffre…"));
    }

    async Task OpenExport() {
        var pick = new OpenFileDialog { Filter = "Export Bitwarden (*.json)|*.json" };
        if (pick.ShowDialog(window) != true) return;
        var answer = await Ask(Request("export", "path", pick.FileName, "password", null), "Lecture de l'export…");
        if (answer.ContainsKey("need")) {
            var password = Secret("Mot de passe de l'export :");
            if (password == null) return;
            answer = await Ask(Request("export", "path", pick.FileName, "password", password), "Déchiffrement de l'export…");
        }
        if (!Fine(answer)) return;
        var skipped = ((IEnumerable)answer["skipped"]).Cast<string>().ToList();
        if (skipped.Count > 0) Say("Non repris (trop longs ou impossibles à taper) :\n" + string.Join("\n", skipped));
    }

    async Task Send() {
        if (!entries.Any(e => e.Checked)) { Say("Aucune entrée cochée."); return; }
        if (!cardRead && !Confirm("Le coffre du Cardputer n'a pas été lu : s'il y en a un, il sera remplacé en entier.\n\nContinuer ?")) return;
        if (removed > 0 && !Confirm(removed + " entrée(s) du coffre actuel sont décochées et seront effacées du Cardputer.\n\nContinuer ?")) return;
        const string sending = "Envoi sur la carte… (zab-os sur son menu principal)";
        var answer = await Ask(Request("send"), sending);
        if (answer.ContainsKey("need")) {
            var phrase = Secret("Nouveau coffre. Phrase secrète (14 caractères au moins, sans accents) :");
            if (phrase == null) return;
            var again = Secret("La même, une seconde fois :");
            if (again == null) return;
            if (phrase != again) { Say("Les deux phrases secrètes diffèrent."); return; }
            answer = await Ask(Request("send", "passphrase", phrase), sending);
        }
        if (!Fine(answer)) {
            if (answer.ContainsKey("can_save") && (bool)answer["can_save"] && Confirm("Enregistrer le coffre (chiffré) dans un fichier, pour le copier vous-même ?")) {
                var save = new SaveFileDialog { FileName = "vault.zvault", Filter = "Coffre zab-os (*.zvault)|*.zvault" };
                if (save.ShowDialog(window) == true) Fine(await Ask(Request("save_file", "path", save.FileName), ""));
            }
            return;
        }
        Say((int)answer["sent"] + " entrée(s) sur le Cardputer.\n\nPensez à supprimer l'export Bitwarden.");
    }

    // ------------------------------------------------------------ le Cardputer et le raccourci

    // Un Cardputer branche : un port serie du fabricant Espressif (VID 303A)
    static string Port() {
        using (var search = new ManagementObjectSearcher(
                   "SELECT Name FROM Win32_PnPEntity WHERE PNPDeviceID LIKE '%VID_303A%' AND Name LIKE '%(COM%'")) {
            foreach (ManagementObject o in search.Get()) return Regex.Match((string)o["Name"], @"COM\d+").Value;
        }
        return null;
    }

    async void WatchDevice() {
        var port = await Task.Run(() => Port());
        var label = Find<TextBlock>("Device");
        label.Text = port != null ? "● Cardputer détecté (" + port + ")" : "○ Cardputer non détecté";
        label.Foreground = Paint(port != null ? "#8FD18F" : "#A4A8B2");
    }

    static void CreateShortcut() {
        var exe = Assembly.GetExecutingAssembly().Location;
        var file = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Zab-OS Coffre.lnk");
        var type = Type.GetTypeFromProgID("WScript.Shell");
        var shell = Activator.CreateInstance(type);
        var link = type.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, shell, new object[] { file });
        Action<string, object> set = (name, value) =>
            link.GetType().InvokeMember(name, BindingFlags.SetProperty, null, link, new[] { value });
        set("TargetPath", exe);
        set("WorkingDirectory", Path.GetDirectoryName(exe));
        set("IconLocation", exe + ",0");
        set("Description", "Gérer le coffre de mots de passe du Cardputer");
        link.GetType().InvokeMember("Save", BindingFlags.InvokeMethod, null, link, null);
    }

    // ------------------------------------------------------------ la fenetre

    Vault() {
        service = Start(FindRoot());
        using (var xaml = Assembly.GetExecutingAssembly().GetManifestResourceStream("Window.xaml")) window = (Window)XamlReader.Load(xaml);
        using (var icon = Assembly.GetExecutingAssembly().GetManifestResourceStream("coffre.ico"))
            window.Icon = BitmapFrame.Create(icon, BitmapCreateOptions.None, BitmapCacheOption.OnLoad);
        window.Width = Math.Min(window.Width, SystemParameters.WorkArea.Width);
        window.Height = Math.Min(window.Height, SystemParameters.WorkArea.Height);
        Find<Button>("Shortcut").Click += (s, e) => {
            try { CreateShortcut(); Find<TextBlock>("Status").Text = "Raccourci créé sur le bureau."; }
            catch (Exception error) { Say("Raccourci impossible : " + error.Message); }
        };
        var search = Find<TextBox>("Search");
        search.TextChanged += (s, e) => {
            Find<TextBlock>("Hint").Visibility = search.Text == "" ? Visibility.Visible : Visibility.Collapsed;
            Draw();
        };
        Find<Button>("Card").Click += (s, e) => Do(ReadCard);
        Find<Button>("Export").Click += (s, e) => Do(OpenExport);
        Find<Button>("Add").Click += (s, e) => Do(() => EditEntry(null));
        Find<Button>("Edit").Click += (s, e) => { if (entries.Any(x => x.Id == selected)) Do(() => EditEntry(selected)); };
        Find<Button>("Delete").Click += (s, e) => {
            var entry = entries.FirstOrDefault(x => x.Id == selected);
            if (entry != null && Confirm("Retirer « " + entry.Name + " » de la liste ?\nElle ne sera pas envoyée."))
                Do(async () => Fine(await Ask(Request("delete", "id", entry.Id), "")));
        };
        foreach (var name in new[] { "All", "None" }) {
            bool value = name == "All";
            Find<Button>(name).Click += (s, e) =>  // celles que la recherche et le filtre montrent
                Do(async () => Fine(await Ask(Request("check", "ids", Visible().Select(x => x.Id).ToArray(), "value", value), "")));
        }
        Find<Button>("Send").Click += (s, e) => Do(Send);
        window.Closing += (s, e) => {
            if (busy) { e.Cancel = true; Say("Attendez la fin de l'opération en cours."); }
        };
        window.Closed += (s, e) => { try { service.StandardInput.Close(); } catch (IOException) { } };
        var timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(4) };
        timer.Tick += (s, e) => WatchDevice();
        window.Loaded += (s, e) => { timer.Start(); WatchDevice(); };
        Draw();
    }

    // --capture image.png : la fenetre avec des entrees inventees, sans toucher a la carte
    async void Capture(string picture) {
        var samples = new[] { new[] { "Banque exemple", "jean@example.org", "x", "JBSWY3DPEHPK3PXP", "https://www.banque.example.org/connexion" },
            new[] { "Code du portail", "", "1234", "", "" }, new[] { "Messagerie", "jean.d@example.org", "x", "", "https://mail.example.org" } };
        foreach (var sample in samples)
            await Ask(Request("save", "id", null, "entry", Enumerable.Range(0, Keys.Length).ToDictionary(i => Keys[i], i => (object)sample[i])), "");
        await Ask(Request("check", "ids", new[] { entries[1].Id }, "value", false), "");
        await Task.Delay(1500);
        var view = (FrameworkElement)window.Content;
        var bitmap = new RenderTargetBitmap((int)view.ActualWidth, (int)view.ActualHeight, 96, 96, PixelFormats.Pbgra32);
        var backdrop = new DrawingVisual();
        using (var dc = backdrop.RenderOpen()) {
            var area = new Rect(0, 0, view.ActualWidth, view.ActualHeight);
            dc.DrawRectangle(window.Background, null, area);
            dc.DrawRectangle(new VisualBrush(view), null, area);
        }
        bitmap.Render(backdrop);
        var png = new PngBitmapEncoder();
        png.Frames.Add(BitmapFrame.Create(bitmap));
        using (var file = File.Create(picture)) png.Save(file);
        window.Close();
    }

    [STAThread]
    static void Main(string[] args) {
        try {
            var vault = new Vault();
            if (args.Length == 2 && args[0] == "--capture") vault.window.Loaded += (s, e) => vault.Capture(args[1]);
            new Application().Run(vault.window);
        } catch (Exception error) {
            MessageBox.Show(error.Message, Title);
        }
    }
}
