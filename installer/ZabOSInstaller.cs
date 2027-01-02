// Zab-OS Installer : choisir les applications de zab-os, puis compiler et installer le firmware.
// La compilation et l'installation restent dans tools/zab_builder.py : cette fenetre le pilote.
// C# 5 : le compilateur livre avec Windows n'en comprend pas davantage (voir build.cmd)
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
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
using WpfPath = System.Windows.Shapes.Path;
using WpfRectangle = System.Windows.Shapes.Rectangle;

class App {
    public string Name, Title, Folder, Category, Description;
    public bool Wifi, Required, Recommended;
    public List<string> Needs, Links;
    public long Size;  // ce qu'elle ajoute a la base quand elle est seule
    public long UsbSize = -1;  // de meme sans Bluetooth, pour celles qui ont les deux liaisons
}

// Un noeud de l'arborescence du menu (voir documentation/menu-zab-os-arbre.html, meme arbre et memes
// icones, mais affiche ici dans la zone centrale plutot que dans une page)
class TNode {
    public string Key, Label;  // Key : nom anglais (firmware, icones) ; Label : texte affiche
    public int Depth;
    public TNode Parent;
    public readonly List<TNode> Children = new List<TNode>();
    public double Y;
    public bool HasApp, Checked;
    public App App;  // l'application correspondante, pour le clic (coche/decoche) ; null pour un dossier
}

class Installer {
    const long Partition = 0x2E0000;

    // Le meme arbre que firmware/src/main.cpp (noms anglais), reconstruit une fois pour la vue
    // "Arborescence" : un dossier est (nom, enfants), une application est juste son nom
    static readonly object[] MenuTree = {
        Tuple.Create("Audio", new object[] {
            Tuple.Create("Player", new object[] { "Web Radio", "Music Player" }),
            Tuple.Create("Tools", new object[] { "Voice Memo", "Sound Meter" }),
            Tuple.Create("Fun", new object[] { "Sound Box", "Moo Box" }),
            Tuple.Create("Guitar", new object[] { "Guitar Tuner", "Metronome" }),
            Tuple.Create("Relaxation", new object[] { "Relax", "Car Travel", "Fireworks" }),
        }),
        "Assistant",
        Tuple.Create("Tools", new object[] {
            "Torch", "Spirit Level", "Calculator", "Converter", "QR Code", "TV Remote", "Morse",
            Tuple.Create("PC", new object[] { "Keyboard", "Air Mouse", "ShortCut", "Vault", "Gamepad" }),
        }),
        Tuple.Create("Organizer", new object[] { "TaskList", "Calendar", "Days Left", "Notepad" }),
        Tuple.Create("Clock", new object[] { "Alarm", "Countdown", "Stopwatch", "Pomodoro", "World Clock" }),
        Tuple.Create("Game", new object[] {
            Tuple.Create("Brain", new object[] { "Mystery Word", "Hangman", "Numbers & Letters", "Minesweeper", "Echo" }),
            Tuple.Create("Action", new object[] { "Marble Maze", "Tightrope", "Brick Breaker", "Reflex Duel", "Word Rain", "Vocalize" }),
            Tuple.Create("Party", new object[] { "Dice", "PassBomb" }),
        }),
        Tuple.Create("Modules", new object[] {
            Tuple.Create("BLE", new object[] { "BLE Scanner", "BLE Radar" }),
            Tuple.Create("Cap LoRa", new object[] { "GPS", "Speedometer", "GPS Track", "Find Back", "Geocaching",
                                                     "Zone Alert", "Sun Clock", "Radio Analyzer" }),
            "MeshChat",
        }),
        Tuple.Create("Internet", new object[] { "Weather", "News" }),
        Tuple.Create("System", new object[] { "Language", "Wallpaper", "Wi-Fi Setup", "Wi-Fi Transfer", "USB Drive", "Charge" }),
    };

    const double TreeRowH = 62, TreeIconS = 40, TreeColW = 190, TreeMargin = 30;
    // Memes couleurs que le reste de la fenetre : vert "Cardputer detecte", jaune "Needs"
    static readonly Color TreeChecked = (Color)ColorConverter.ConvertFromString("#8FD18F");
    static readonly Color TreeUnchecked = (Color)ColorConverter.ConvertFromString("#FFC861");
    static readonly Dictionary<string, string> NeedNames = new Dictionary<string, string> {
        { "pc", "Serveur sur le PC" }, { "cap_lora", "Cap LoRa" }, { "other_partition", "Autre partition" } };

    readonly string root, python;
    readonly Window window;
    readonly List<App> apps = new List<App>();
    readonly HashSet<string> picked = new HashSet<string>();
    long baseSize, fullSize;
    string category = "Tout", state = "all";
    // le carrousel : les images lues une fois, celle montree par application, et ce qui tourne tout seul
    readonly Dictionary<string, List<BitmapImage>> pictures = new Dictionary<string, List<BitmapImage>>();
    readonly Dictionary<string, int> shownPicture = new Dictionary<string, int>();
    readonly List<Action> turning = new List<Action>();
    bool busy, listing;
    Dictionary<string, string> renamed = new Dictionary<string, string>();
    bool usbOnly;  // les applications a deux liaisons sont compilees sans Bluetooth  // listing : la liste des packs se remplit, ce n'est pas un choix

    T Find<T>(string name) where T : class { return window.FindName(name) as T; }

    static Brush Paint(string color) { return (Brush)new BrushConverter().ConvertFromString(color); }

    static TextBlock Text(string text, string color, double size) {
        return new TextBlock { Text = text, Foreground = Paint(color), FontSize = size };
    }

    // ------------------------------------------------------------ le projet et le catalogue

    // Le dossier zab-os : celui de l'executable ou l'un de ses parents
    static string FindRoot() {
        for (var d = new DirectoryInfo(AppDomain.CurrentDomain.BaseDirectory); d != null; d = d.Parent) {
            if (File.Exists(Path.Combine(d.FullName, "tools", "zab_builder.py"))) return d.FullName;
        }
        throw new Exception("Dossier zab-os introuvable : placez l'application dans zab-os\\installer.");
    }

    // Lance zab_builder.py et rend sa sortie ; le code de retour dit si la compilation a reussi
    Tuple<int, string, string> Builder(string arguments) {
        var start = new ProcessStartInfo(python, "\"" + Path.Combine(root, "tools", "zab_builder.py") + "\" " + arguments) {
            WorkingDirectory = root, UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardOutput = true, RedirectStandardError = true,
            StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8 };
        start.EnvironmentVariables["PYTHONUTF8"] = "1";
        using (var process = Process.Start(start)) {
            var errors = process.StandardError.ReadToEndAsync();
            string output = process.StandardOutput.ReadToEnd();
            process.WaitForExit();
            return Tuple.Create(process.ExitCode, output, errors.Result);
        }
    }

    static object Json(string text) { return new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.DeserializeObject(text); }

    static List<string> Strings(object list) { return ((IEnumerable)list).Cast<object>().Select(o => (string)o).ToList(); }

    void Load() {
        var listed = Builder("list --json");
        if (listed.Item1 != 0) throw new Exception("Catalogue illisible :\n" + listed.Item3);
        var sizes = (Dictionary<string, object>)Json(File.ReadAllText(Path.Combine(root, "catalog", "sizes.json")));
        baseSize = Convert.ToInt64(sizes["base"]);
        fullSize = Convert.ToInt64(sizes["full"]);
        var each = (Dictionary<string, object>)sizes["apps"];
        foreach (Dictionary<string, object> a in (IEnumerable)Json(listed.Item2)) {
            var app = new App {
                Name = (string)a["name"], Title = (string)a["title"], Folder = (string)a["folder"],
                Description = (string)a["description"], Wifi = (bool)a["wifi"], Required = (bool)a["required"],
                Recommended = (bool)a["recommended"], Needs = Strings(a["needs"]), Links = Strings(a["links"]) };
            if (app.Folder == "") app.Folder = "Assistant";
            app.Category = app.Folder.Split('>')[0].Trim();
            object size;
            app.Size = each.TryGetValue(app.Name, out size) ? Convert.ToInt64(size) : 0;
            object usb;
            if (sizes.ContainsKey("usb") && ((Dictionary<string, object>)sizes["usb"]).TryGetValue(app.Name, out usb))
                app.UsbSize = Convert.ToInt64(usb);
            apps.Add(app);
        }
    }

    // ------------------------------------------------------------ la selection

    App ByName(string name) { return apps.FirstOrDefault(a => a.Name == name); }

    void Add(string name) {
        string now;  // les anciens packs peuvent citer des applications fondues dans une autre
        if (renamed.TryGetValue(name, out now)) name = now;
        var app = ByName(name);
        if (app == null || !picked.Add(name)) return;
        foreach (var link in app.Links) Add(link);
    }

    // Retirer une application retire aussi celles qui ne marchent pas sans elle
    void Remove(string name) {
        var app = ByName(name);
        if (app == null || app.Required || !picked.Remove(name)) return;
        foreach (var other in apps.Where(a => a.Links.Contains(name)).ToList()) Remove(other.Name);
    }

    void Select(IEnumerable<string> names) {
        picked.Clear();
        foreach (var a in apps.Where(a => a.Required)) Add(a.Name);
        foreach (var name in names) Add(name);
    }

    string LastFile { get { return Path.Combine(root, "installer", "selection.json"); } }

    static void Write(string file, IEnumerable<string> names, bool usb) {
        File.WriteAllText(file, new JavaScriptSerializer().Serialize(
            new Dictionary<string, object> { { "apps", names.ToArray() }, { "usb_only", usb } }));
    }

    static bool ReadUsb(string file) {
        object usb;
        return ((Dictionary<string, object>)Json(File.ReadAllText(file))).TryGetValue("usb_only", out usb) && (bool)usb;
    }

    long SizeOf(App a) { return usbOnly && a.UsbSize >= 0 ? a.UsbSize : a.Size; }

    static List<string> Read(string file) { return Strings(((Dictionary<string, object>)Json(File.ReadAllText(file)))["apps"]); }

    // ------------------------------------------------------------ les packs : des selections nommees

    string PackFolder { get { return Path.Combine(root, "packs"); } }

    string PackFile(string name) { return Path.Combine(PackFolder, name + ".json"); }

    // La liste des packs ; celui qui correspond exactement a la selection est montre
    void ListPacks() {
        var box = Find<ComboBox>("Packs");
        listing = true;
        box.Items.Clear();
        string current = null;
        if (Directory.Exists(PackFolder)) {
            foreach (var file in Directory.GetFiles(PackFolder, "*.json").OrderBy(f => f)) {
                var name = Path.GetFileNameWithoutExtension(file);
                box.Items.Add(name);
                try {
                    var wanted = new HashSet<string>(Read(file).Where(n => ByName(n) != null));
                    wanted.UnionWith(apps.Where(a => a.Required).Select(a => a.Name));
                    if (wanted.SetEquals(picked) && ReadUsb(file) == usbOnly) current = name;
                } catch (Exception) { }  // un fichier abime reste liste : son chargement dira pourquoi
            }
        }
        box.SelectedItem = current;
        box.IsEnabled = !busy && box.Items.Count > 0;
        Find<Button>("DeletePack").IsEnabled = !busy && current != null;
        listing = false;
    }

    void LoadPack(string name) {
        try { Select(Read(PackFile(name))); SetUsb(ReadUsb(PackFile(name))); }
        catch (Exception error) { MessageBox.Show(window, "Pack illisible : " + error.Message, "Zab-OS Installer"); }
        Draw();
        Find<TextBlock>("Status").Text = "Pack « " + name + " » chargé.";
    }

    // Une petite fenetre pour nommer le pack ; null si on renonce
    string AskName(string proposed) {
        var box = new TextBox { Text = proposed, Padding = new Thickness(6, 4, 6, 4), Margin = new Thickness(0, 8, 0, 12) };
        var ok = new System.Windows.Controls.Button { Content = "Enregistrer", IsDefault = true, Width = 100, Margin = new Thickness(0, 0, 8, 0) };
        var cancel = new System.Windows.Controls.Button { Content = "Annuler", IsCancel = true, Width = 100 };
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
        buttons.Children.Add(ok);
        buttons.Children.Add(cancel);
        var body = new StackPanel { Margin = new Thickness(16) };
        body.Children.Add(new TextBlock { Text = "Nom du pack :" });
        body.Children.Add(box);
        body.Children.Add(buttons);
        var dialog = new Window { Title = "Enregistrer le pack", Content = body, Width = 340, SizeToContent = SizeToContent.Height,
            ResizeMode = ResizeMode.NoResize, Owner = window, WindowStartupLocation = WindowStartupLocation.CenterOwner };
        ok.Click += (s, e) => dialog.DialogResult = true;
        dialog.Loaded += (s, e) => { box.Focus(); box.SelectAll(); };
        if (dialog.ShowDialog() != true) return null;
        // les caracteres interdits dans un nom de fichier deviennent des tirets
        var name = string.Join("-", box.Text.Trim().Split(Path.GetInvalidFileNameChars())).Trim('.', ' ');
        return name == "" ? null : name;
    }

    void SavePack() {
        var name = AskName(Find<ComboBox>("Packs").SelectedItem as string ?? "Mon pack");
        if (name == null) return;
        if (File.Exists(PackFile(name)) && MessageBox.Show(window, "Remplacer le pack « " + name + " » ?", "Zab-OS Installer",
                MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        Directory.CreateDirectory(PackFolder);
        Write(PackFile(name), picked, usbOnly);
        ListPacks();
        Find<TextBlock>("Status").Text = "Pack « " + name + " » enregistré.";
    }

    void DeletePack() {
        var name = Find<ComboBox>("Packs").SelectedItem as string;
        if (name == null || MessageBox.Show(window, "Supprimer le pack « " + name + " » ?", "Zab-OS Installer",
                MessageBoxButton.YesNo, MessageBoxImage.Warning, MessageBoxResult.No) != MessageBoxResult.Yes) return;
        File.Delete(PackFile(name));
        ListPacks();
        Find<TextBlock>("Status").Text = "Pack « " + name + " » supprimé.";
    }

    // Les bibliotheques sont partagees : le Bluetooth compte une fois, le reste a moitie apres la plus
    // grosse application. Regle calee sur des compilations reelles, jamais plus que le firmware complet
    long Estimate() {
        var sizes = apps.Where(a => picked.Contains(a.Name) && !a.Required).Select(a => SizeOf(a)).OrderByDescending(v => v).ToList();
        var radio = sizes.Where(v => v > 500000).ToList();
        var others = sizes.Where(v => v <= 500000).ToList();
        long total = baseSize + (radio.Count > 0 ? radio.Max() + radio.Sum(v => v - radio.Min() + 4000) : 0);
        for (int i = 0; i < others.Count; i++) total += i > 0 ? others[i] / 2 : others[i];
        return Math.Min(fullSize, total);
    }

    // ------------------------------------------------------------ l'arborescence (vue "Arborescence")

    Dictionary<string, string> french;  // nom anglais -> francais, lu une fois dans firmware/i18n/*.txt
    int treeCounter;

    Dictionary<string, string> FrenchMap() {
        if (french != null) return french;
        french = new Dictionary<string, string>();
        foreach (var file in Directory.GetFiles(Path.Combine(root, "firmware", "i18n"), "*.txt"))
            foreach (var line in File.ReadAllLines(file, Encoding.UTF8)) {
                if (line.StartsWith("#") || line.Trim() == "") continue;
                var parts = line.Split('|');
                if (parts.Length >= 2 && !french.ContainsKey(parts[0])) french[parts[0]] = parts[1];
            }
        return french;
    }

    string FrenchName(string key) { string v; return FrenchMap().TryGetValue(key, out v) ? v : key; }

    static string Slug(string name) {
        var s = name.ToLowerInvariant().Replace("&", "and").Replace("'", "");
        return Regex.Replace(s, "[^a-z0-9]+", "-").Trim('-');
    }

    // Chemin anglais complet (racine -> noeud), meme regle que tools/capture_apps.py : sert a retrouver
    // l'icone dans documentation/screens/menu-icons/, faite une fois depuis les vraies captures du menu
    string PathKey(TNode n) {
        var parts = new List<string>();
        for (var t = n; t != null; t = t.Parent) parts.Insert(0, t.Key);
        return Slug(string.Join("-", parts));
    }

    string IconFile(TNode n) {
        var file = Path.Combine(root, "documentation", "screens", "menu-icons", PathKey(n) + ".png");
        return File.Exists(file) ? file : null;
    }

    TNode BuildTNode(object entry, TNode parent, int depth) {
        var folder = entry as Tuple<string, object[]>;
        var node = new TNode { Key = folder != null ? folder.Item1 : (string)entry, Parent = parent, Depth = depth };
        if (folder != null) foreach (var child in folder.Item2) node.Children.Add(BuildTNode(child, node, depth + 1));
        var app = ByName(node.Key);
        node.App = app;
        node.HasApp = app != null;
        node.Checked = app != null && picked.Contains(app.Name);
        node.Label = app != null ? app.Title : FrenchName(node.Key);
        return node;
    }

    // Les applications sous un noeud : lui-meme s'il en est une, sinon toutes celles de ses enfants
    static void CollectTreeApps(TNode n, List<App> into) {
        if (n.App != null) { into.Add(n.App); return; }
        foreach (var c in n.Children) CollectTreeApps(c, into);
    }

    // Vert des qu'au moins une application sous ce noeud est cochee (en cascade jusqu'au niveau 1) ;
    // jaune seulement si aucune ne l'est
    Color NodeFill(TNode n) {
        var under = new List<App>();
        CollectTreeApps(n, under);
        return under.Any(a => picked.Contains(a.Name)) ? TreeChecked : TreeUnchecked;
    }

    // Les icones sont en 3 couleurs exactement : l'accent (orange par defaut, ou celui choisi sur le
    // Cardputer), le glyphe en noir, et des coins transparents. On ne change que l'accent : le glyphe
    // (noir) et la transparence restent, pour garder l'icone lisible
    static BitmapSource RecolorIcon(string file, Color fill) {
        var source = new BitmapImage();
        source.BeginInit();
        source.CacheOption = BitmapCacheOption.OnLoad;
        source.UriSource = new Uri(file);
        source.EndInit();
        var converted = new FormatConvertedBitmap(source, PixelFormats.Bgra32, null, 0);
        int w = converted.PixelWidth, h = converted.PixelHeight, stride = w * 4;
        var pixels = new byte[h * stride];
        converted.CopyPixels(pixels, stride, 0);
        for (int i = 0; i < pixels.Length; i += 4) {
            if (pixels[i + 3] == 0 || (pixels[i] == 0 && pixels[i + 1] == 0 && pixels[i + 2] == 0)) continue;
            pixels[i] = fill.B; pixels[i + 1] = fill.G; pixels[i + 2] = fill.R;
        }
        var result = new WriteableBitmap(w, h, converted.DpiX, converted.DpiY, PixelFormats.Bgra32, null);
        result.WritePixels(new Int32Rect(0, 0, w, h), pixels, stride, 0);
        result.Freeze();
        return result;
    }

    // Bas vers le haut, comme documentation/menu-zab-os-arbre.html : une feuille prend la prochaine
    // ligne libre, un dossier se place au milieu de ses enfants
    double AssignTreeY(List<TNode> nodes) {
        var ys = new List<double>();
        foreach (var n in nodes) {
            n.Y = n.Children.Count > 0 ? AssignTreeY(n.Children) : treeCounter++ * TreeRowH;
            ys.Add(n.Y);
        }
        return ys.Average();
    }

    void DrawTree() {
        var canvas = Find<Canvas>("TreeCanvas");
        canvas.Children.Clear();
        treeCounter = 0;
        var roots = MenuTree.Select(e => BuildTNode(e, null, 0)).ToList();
        AssignTreeY(roots);
        canvas.Width = TreeMargin * 2 + 3 * TreeColW;
        canvas.Height = TreeMargin * 2 + treeCounter * TreeRowH;
        Action<TNode> walk = null;
        walk = n => {
            double x = TreeMargin + n.Depth * TreeColW, y = TreeMargin + n.Y;
            if (n.Parent != null) {
                double px = TreeMargin + n.Parent.Depth * TreeColW + TreeIconS, py = TreeMargin + n.Parent.Y + TreeIconS / 2;
                double cx = px + (x - px) / 2, cy = y + TreeIconS / 2;
                var figure = new PathFigure { StartPoint = new Point(px, py) };
                figure.Segments.Add(new BezierSegment(new Point(cx, py), new Point(cx, cy), new Point(x, cy), true));
                var geometry = new PathGeometry();
                geometry.Figures.Add(figure);
                canvas.Children.Add(new WpfPath { Data = geometry, Stroke = Paint("#3A3F4A"), StrokeThickness = 1.3 });
            }
            var iconFile = IconFile(n);
            FrameworkElement icon;
            if (iconFile != null) {
                var source = RecolorIcon(iconFile, NodeFill(n));
                icon = new Image { Width = TreeIconS, Height = TreeIconS, Source = source };
            } else {
                icon = new WpfRectangle { Width = TreeIconS, Height = TreeIconS, RadiusX = 6, RadiusY = 6,
                    Stroke = Paint("#3A3F4A"), StrokeDashArray = new DoubleCollection { 3, 2 } };
            }
            Canvas.SetLeft(icon, x);
            Canvas.SetTop(icon, y);
            var here = n;  // un dossier (coche/decoche toutes ses applications) ou une application seule
            icon.Cursor = Cursors.Hand;
            icon.MouseLeftButtonUp += (s, e) => {
                if (busy) return;
                var under = new List<App>();
                CollectTreeApps(here, under);
                bool full = under.Count > 0 && under.All(a => picked.Contains(a.Name));
                foreach (var a in under) { if (full) Remove(a.Name); else Add(a.Name); }
                Draw();
            };
            canvas.Children.Add(icon);
            var label = Text(n.Label, n.HasApp && !n.Checked ? "#6F7480" : "#E8E8EA", 11);
            label.TextAlignment = TextAlignment.Center;
            label.Width = TreeColW - 14;
            Canvas.SetLeft(label, x + TreeIconS / 2 - (TreeColW - 14) / 2);
            Canvas.SetTop(label, y + TreeIconS + 3);
            canvas.Children.Add(label);
            foreach (var c in n.Children) walk(c);
        };
        foreach (var r in roots) walk(r);
    }

    // ------------------------------------------------------------ l'affichage

    bool Matches(App a) {
        var words = Find<TextBox>("Search").Text.Trim();
        return (category == "Tout" || a.Category == category) &&
               CultureInfo.CurrentCulture.CompareInfo.IndexOf(a.Title + " " + a.Name + " " + a.Description, words,
                   CompareOptions.IgnoreCase | CompareOptions.IgnoreNonSpace) >= 0;
    }

    List<App> Visible() {
        return apps.Where(a => Matches(a) && (state == "all" || (state == "on") == picked.Contains(a.Name))).ToList();
    }

    static string Mo(long n) { return (n / 1e6).ToString("0.00", CultureInfo.GetCultureInfo("fr-FR")) + " Mo"; }

    Button Flat(string text, bool on, Action click) {
        var button = new Button { Content = text, Background = Paint(on ? "#2B3A4A" : "#00000000"),
            Foreground = Paint(on ? "#3FD7E8" : "#E8E8EA"), FontWeight = FontWeights.Normal };
        button.Click += (s, e) => click();
        return button;
    }

    static Border Tag(string text, bool warn) {
        return new Border { Background = Paint(warn ? "#4D3A14" : "#343946"), CornerRadius = new CornerRadius(9),
            Padding = new Thickness(7, 1, 7, 2), Margin = new Thickness(0, 0, 5, 3),
            Child = Text(text, warn ? "#FFC861" : "#C9CCD4", 10.5) };
    }

    // ------------------------------------------------------------ les captures

    // Les captures d'une application : catalog/screens/<nom du menu>/*.png, dans l'ordre des noms
    List<BitmapImage> Pictures(string name) {
        List<BitmapImage> found;
        if (pictures.TryGetValue(name, out found)) return found;
        found = new List<BitmapImage>();
        var folder = Path.Combine(root, "catalog", "screens", name);
        if (Directory.Exists(folder)) {
            foreach (var file in Directory.GetFiles(folder, "*.png").OrderBy(f => f)) {
                var image = new BitmapImage();
                image.BeginInit();
                image.CacheOption = BitmapCacheOption.OnLoad;  // le fichier reste libre
                image.UriSource = new Uri(file);
                image.EndInit();
                found.Add(image);
            }
        }
        pictures[name] = found;
        return found;
    }

    // L'ecran de l'application en haut de sa tuile ; a plusieurs captures : elles defilent, sauf sous la
    // souris, ou des fleches permettent de les parcourir
    UIElement Screen(App a) {
        var all = Pictures(a.Name);
        var frame = new Grid { Height = 135, Margin = new Thickness(0, 0, 0, 8), Background = Paint("#000000") };
        if (all.Count == 0) {
            var none = Text("Pas de capture", "#5A6070", 12);
            none.HorizontalAlignment = HorizontalAlignment.Center;
            none.VerticalAlignment = VerticalAlignment.Center;
            frame.Children.Add(none);
            return frame;
        }
        var picture = new Image { Stretch = Stretch.Uniform, MaxWidth = 240 };
        // des pixels nets quand l'ecran est a 100 ou 200 % ; sinon un lissage, qui ne mange pas de colonnes
        double zoom = VisualTreeHelper.GetDpi(window).DpiScaleX;
        RenderOptions.SetBitmapScalingMode(picture,
            zoom == Math.Floor(zoom) ? BitmapScalingMode.NearestNeighbor : BitmapScalingMode.HighQuality);
        frame.Children.Add(picture);
        var count = Text("", "#FFFFFF", 10);
        var badge = new Border { Background = Paint("#B0000000"), CornerRadius = new CornerRadius(7), Padding = new Thickness(6, 0, 6, 1),
            HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(4),
            Child = count, Visibility = all.Count > 1 ? Visibility.Visible : Visibility.Collapsed };
        frame.Children.Add(badge);
        Action<int> show = step => {
            int at;
            shownPicture.TryGetValue(a.Name, out at);
            at = ((at + step) % all.Count + all.Count) % all.Count;
            shownPicture[a.Name] = at;
            picture.Source = all[at];
            count.Text = (at + 1) + " / " + all.Count;
        };
        show(0);
        if (all.Count == 1) return frame;
        foreach (var side in new[] { -1, 1 }) {
            var step = side;
            var arrow = new System.Windows.Controls.Button { Content = side < 0 ? "‹" : "›", FontSize = 16, Padding = new Thickness(8, 0, 8, 3),
                Background = Paint("#C0000000"), VerticalAlignment = VerticalAlignment.Center, Visibility = Visibility.Hidden,
                HorizontalAlignment = side < 0 ? HorizontalAlignment.Left : HorizontalAlignment.Right };
            arrow.Click += (s, e) => { show(step); e.Handled = true; };
            // la tuile se coche au relachement de la souris : la fleche ne doit pas le lui transmettre
            arrow.MouseLeftButtonUp += (s, e) => e.Handled = true;
            frame.Children.Add(arrow);
            frame.MouseEnter += (s, e) => arrow.Visibility = Visibility.Visible;
            frame.MouseLeave += (s, e) => arrow.Visibility = Visibility.Hidden;
        }
        turning.Add(() => { if (!frame.IsMouseOver) show(1); });
        return frame;
    }

    UIElement Card(App a) {
        bool on = picked.Contains(a.Name);
        var check = new CheckBox { IsChecked = on, IsEnabled = !a.Required, IsHitTestVisible = false, Focusable = false,
            Margin = new Thickness(0, 2, 7, 0) };
        var head = new StackPanel { Orientation = Orientation.Horizontal };
        head.Children.Add(check);
        var title = Text(a.Title, "#E8E8EA", 13);
        title.FontWeight = FontWeights.SemiBold;
        head.Children.Add(title);
        var text = Text(a.Description, "#A4A8B2", 12);
        text.TextWrapping = TextWrapping.Wrap;
        text.TextTrimming = TextTrimming.CharacterEllipsis;
        text.LineHeight = 16;
        text.Height = 48;
        text.Margin = new Thickness(0, 6, 0, 6);
        var tags = new WrapPanel();
        tags.Children.Add(Tag(a.Folder, false));
        tags.Children.Add(Tag(a.Required ? "Obligatoire" : Math.Max(1, (SizeOf(a) + 500) / 1000) + " Ko seule", false));
        foreach (var need in a.Needs) tags.Children.Add(Tag(NeedNames.ContainsKey(need) ? NeedNames[need] : need, true));
        if (a.Wifi) tags.Children.Add(Tag("Wi-Fi", false));
        var body = new StackPanel();
        body.Children.Add(Screen(a));
        body.Children.Add(head);
        body.Children.Add(text);
        body.Children.Add(tags);
        var card = new Border { Margin = new Thickness(5), Padding = new Thickness(10), CornerRadius = new CornerRadius(8),
            BorderThickness = new Thickness(1), BorderBrush = Paint(on ? "#3FD7E8" : "#30343D"),
            Background = Paint(on ? "#1D2B33" : "#1F2229"), Child = body, Cursor = Cursors.Hand, ToolTip = new ToolTip {
                Content = new TextBlock { Text = a.Description, TextWrapping = TextWrapping.Wrap, MaxWidth = 420 } } };
        card.MouseLeftButtonUp += (s, e) => {
            if (busy) return;
            if (picked.Contains(a.Name)) Remove(a.Name); else Add(a.Name);
            Draw();
        };
        return card;
    }

    void Draw() {
        var categories = Find<StackPanel>("Categories");
        categories.Children.Clear();
        foreach (var name in new[] { "Tout" }.Concat(apps.Select(a => a.Category).Distinct())) {
            var chosen = name;
            var button = Flat(name, category == name, () => { category = chosen; Draw(); Find<ScrollViewer>("Scroll").ScrollToTop(); });
            button.HorizontalContentAlignment = HorizontalAlignment.Left;
            categories.Children.Add(button);
        }
        var here = apps.Where(Matches).ToList();
        int on = here.Count(a => picked.Contains(a.Name));
        var states = Find<StackPanel>("States");
        states.Children.Clear();
        foreach (var f in new[] { Tuple.Create("all", "Toutes", here.Count), Tuple.Create("on", "Cochées", on),
                                  Tuple.Create("off", "Décochées", here.Count - on) }) {
            var key = f.Item1;
            states.Children.Add(Flat(f.Item2 + " (" + f.Item3 + ")", state == key, () => { state = key; Draw(); }));
        }
        states.Children.Add(Flat("Arborescence", state == "tree", () => { state = "tree"; Draw(); }));
        Find<ScrollViewer>("Scroll").Visibility = state == "tree" ? Visibility.Collapsed : Visibility.Visible;
        Find<ScrollViewer>("TreeScroll").Visibility = state == "tree" ? Visibility.Visible : Visibility.Collapsed;
        var all = Find<Button>("All");
        if (state == "tree") {
            DrawTree();
            all.IsEnabled = false;
        } else {
            var cards = Find<WrapPanel>("Cards");
            cards.Children.Clear();
            turning.Clear();
            var visible = Visible();
            foreach (var a in visible) cards.Children.Add(Card(a));
            // Le bouton ne touche que ce qui est affiche : section, recherche et filtre
            var free = visible.Where(a => !a.Required).ToList();
            bool full = free.Count > 0 && free.All(a => picked.Contains(a.Name));
            all.Content = (full ? "Tout décocher" : "Tout cocher") + " (" + free.Count + ")";
            all.IsEnabled = free.Count > 0 && !busy;
        }
        DrawCart();
        ListPacks();
    }

    void DrawCart() {
        var chosen = apps.Where(a => picked.Contains(a.Name)).ToList();
        Find<TextBlock>("CartTitle").Text = "Panier : " + chosen.Count + " applications";
        var cart = Find<StackPanel>("Cart");
        cart.Children.Clear();
        foreach (var a in chosen) {
            var line = new DockPanel { Margin = new Thickness(0, 3, 0, 3) };
            FrameworkElement end;
            if (a.Required) end = Text("obligatoire", "#A4A8B2", 12);
            else {
                var name = a.Name;
                var cross = Flat("✕", false, () => { if (!busy) { Remove(name); Draw(); } });
                cross.Padding = new Thickness(6, 0, 6, 0);
                end = cross;
            }
            DockPanel.SetDock(end, Dock.Right);
            line.Children.Add(end);
            line.Children.Add(Text(a.Title, "#E8E8EA", 13));
            cart.Children.Add(line);
        }
        var needs = chosen.SelectMany(a => a.Needs).Distinct().Select(n => NeedNames.ContainsKey(n) ? NeedNames[n] : n).ToList();
        Find<TextBlock>("Needs").Text = needs.Count > 0 ? "Prévoir : " + string.Join(", ", needs) : "";
        long size = Estimate();
        Find<TextBlock>("SizeText").Text = "Environ " + Mo(size) + " sur " + Mo(Partition);
        var gauge = Find<Border>("Gauge");
        gauge.Width = Math.Min(1.0, (double)size / Partition) * 260;
        gauge.Background = Paint(size > Partition ? "#E85B5B" : "#3FD7E8");
    }

    // ------------------------------------------------------------ compiler, installer

    // Cocher la case declenche Draw() par son evenement
    void SetUsb(bool on) { Find<CheckBox>("UsbOnly").IsChecked = on; }

    void Working(bool on, string message) {
        busy = on;
        Find<CheckBox>("UsbOnly").IsEnabled = !on;
        Find<ProgressBar>("Busy").Visibility = on ? Visibility.Visible : Visibility.Collapsed;
        foreach (var name in new[] { "SavePack", "DeletePack", "Compile", "Install", "All" }) Find<Button>(name).IsEnabled = !on;
        Find<ComboBox>("Packs").IsEnabled = !on;
        Find<TextBlock>("Status").Text = message;
    }

    // Compile la selection (et l'installe) sans bloquer la fenetre ; rend le message a montrer
    async Task<string> Run(bool install) {
        var profile = Path.Combine(Path.GetTempPath(), "zabos-selection.json");
        Write(profile, picked, usbOnly);
        Write(LastFile, picked, usbOnly);
        Working(true, install ? "Compilation et installation en cours, ne débranchez pas le Cardputer..." : "Compilation en cours...");
        string message;
        try {
            var arguments = "build --profile \"" + profile + "\"" + (install ? " --install" : "");
            var done = await Task.Run(() => Builder(arguments));
            var line = done.Item2.Split('\n').LastOrDefault(l => l.TrimStart().StartsWith("{"));
            if (line == null) throw new Exception((done.Item3 + done.Item2).Trim());
            var result = (Dictionary<string, object>)Json(line);
            if (!(bool)result["ok"]) throw new Exception(string.Join("\n", Strings(result["errors"])));
            long size = Convert.ToInt64(result["size"]);
            message = (install ? "Installé. " : "Compilé. ") + "Taille exacte : " + Mo(size) + " sur " + Mo(Partition) + ".";
            if (!(bool)result["fits"]) message += " Trop gros pour la partition : retirez des applications.";
            if (result.ContainsKey("card") && !(bool)result["card"]) message += " La copie sur la carte SD a échoué.";
        } catch (Exception e) {
            var details = e.Message.Length > 1500 ? e.Message.Substring(e.Message.Length - 1500) : e.Message;
            message = "Échec :\n" + details;
        }
        Working(false, message);
        Draw();
        return message;
    }

    async void Install() {
        if (Estimate() > Partition) {
            MessageBox.Show(window, "La sélection est trop grosse pour la partition zab-os.", "Zab-OS Installer");
            return;
        }
        var question = "Installer " + picked.Count + " applications sur le Cardputer ?\n" +
            (apps.Count - picked.Count) + " ne seront pas dans le menu.\n\nBranchez le Cardputer en USB, sur un menu, " +
            "hors du mode USB Drive.\nSeule la partition zab-os est réécrite : M5Launcher n'est pas touché.";
        if (MessageBox.Show(window, question, "Zab-OS Installer", MessageBoxButton.YesNo, MessageBoxImage.Question,
                MessageBoxResult.No) != MessageBoxResult.Yes) return;
        var message = await Run(true);
        MessageBox.Show(window, message, "Zab-OS Installer");
    }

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

    // ------------------------------------------------------------ le raccourci sur le bureau

    // Cree (ou remet a jour) le raccourci vers cet executable ; son icone est celle de l'application
    static string CreateShortcut() {
        var exe = Assembly.GetExecutingAssembly().Location;
        var file = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Zab-OS Installer.lnk");
        var type = Type.GetTypeFromProgID("WScript.Shell");
        var shell = Activator.CreateInstance(type);
        var link = type.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, shell, new object[] { file });
        Action<string, object> set = (name, value) =>
            link.GetType().InvokeMember(name, BindingFlags.SetProperty, null, link, new[] { value });
        set("TargetPath", exe);
        set("WorkingDirectory", Path.GetDirectoryName(exe));
        set("IconLocation", exe + ",0");
        set("Description", "Choisir les applications de zab-os et les installer");
        link.GetType().InvokeMember("Save", BindingFlags.InvokeMethod, null, link, null);
        return file;
    }

    // ------------------------------------------------------------ la fenetre

    Installer() {
        root = FindRoot();
        python = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".platformio", "penv", "Scripts", "python.exe");
        if (!File.Exists(python)) throw new Exception("PlatformIO est nécessaire pour compiler : " + python + " est introuvable.");
        using (var xaml = Assembly.GetExecutingAssembly().GetManifestResourceStream("Window.xaml")) window = (Window)XamlReader.Load(xaml);
        using (var icon = Assembly.GetExecutingAssembly().GetManifestResourceStream("zabos.ico"))
            window.Icon = BitmapFrame.Create(icon, BitmapCreateOptions.None, BitmapCacheOption.OnLoad);
        Find<Button>("Shortcut").Click += (s, e) => {
            try { CreateShortcut(); Find<TextBlock>("Status").Text = "Raccourci créé sur le bureau."; }
            catch (Exception error) { MessageBox.Show(window, "Raccourci impossible : " + error.Message, "Zab-OS Installer"); }
        };
        // Sur un petit ecran (ou agrandi par Windows), la fenetre ne depasse pas la zone de travail
        window.Width = Math.Min(window.Width, SystemParameters.WorkArea.Width);
        window.Height = Math.Min(window.Height, SystemParameters.WorkArea.Height);
        window.MinWidth = Math.Min(window.MinWidth, window.Width);
        // Au moins trois tuiles de front, qui se partagent la largeur, barre de defilement deduite
        var tiles = Find<WrapPanel>("Cards");
        tiles.SizeChanged += (s, e) => {
            if (!e.WidthChanged) return;
            double width = tiles.ActualWidth;
            int columns = Math.Max(3, (int)(width / 268));
            if (width / columns < 200) columns = Math.Max(1, (int)(width / 200));
            // largeur paire : une capture de 240 points tombe alors pile sur des pixels entiers
            tiles.ItemWidth = 2 * Math.Floor(width / columns / 2);
        };
        Load();
        // La premiere fois tout est coche, comme le firmware complet : rien ne disparait sans qu'on le veuille
        Select(File.Exists(LastFile) ? Read(LastFile) : apps.Select(a => a.Name).ToList());
        var usbBox = Find<CheckBox>("UsbOnly");
        usbBox.IsChecked = usbOnly = File.Exists(LastFile) && ReadUsb(LastFile);
        usbBox.Checked += (s, e) => { usbOnly = true; Draw(); };
        usbBox.Unchecked += (s, e) => { usbOnly = false; Draw(); };
        var search = Find<TextBox>("Search");
        search.TextChanged += (s, e) => {
            Find<TextBlock>("Hint").Visibility = search.Text == "" ? Visibility.Visible : Visibility.Collapsed;
            Draw();
        };
        Find<Button>("All").Click += (s, e) => {
            var free = Visible().Where(a => !a.Required).ToList();
            bool full = free.All(a => picked.Contains(a.Name));
            foreach (var a in free) { if (full) Remove(a.Name); else Add(a.Name); }
            Draw();
        };
        Find<ComboBox>("Packs").SelectionChanged += (s, e) => {
            var name = Find<ComboBox>("Packs").SelectedItem as string;
            if (listing || name == null) return;
            // apres l'evenement : Draw() reconstruit la liste qui vient de le lever
            window.Dispatcher.BeginInvoke(new Action(() => LoadPack(name)));
        };
        Find<Button>("SavePack").Click += (s, e) => SavePack();
        Find<Button>("DeletePack").Click += (s, e) => DeletePack();
        Find<Button>("Compile").Click += async (s, e) => await Run(false);
        Find<Button>("Install").Click += (s, e) => Install();
        window.Closing += (s, e) => {
            if (busy) {  // couper une installation en route laisserait zab-os a moitie ecrit
                e.Cancel = true;
                MessageBox.Show(window, "Attendez la fin de l'opération en cours.", "Zab-OS Installer");
            } else Write(LastFile, picked, usbOnly);
        };
        var timer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(4) };
        timer.Tick += (s, e) => WatchDevice();
        window.Loaded += (s, e) => { timer.Start(); WatchDevice(); };
        var carousel = new DispatcherTimer { Interval = TimeSpan.FromSeconds(2.5) };
        carousel.Tick += (s, e) => { foreach (var turn in turning) turn(); };
        carousel.Start();
        Draw();
    }

    void Snapshot(string picture) {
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
    }

    // --capture image.png : l'image de la documentation, sur une selection d'exemple ; rien n'est enregistre
    async void Capture(string picture) {
        var saved = File.Exists(LastFile) ? File.ReadAllText(LastFile) : null;
        SetUsb(false);
        Select(new[] { "Dice", "PassBomb", "Vocalize", "Reflex Duel", "Mystery Word", "Weather", "News", "Web Radio", "USB Drive" });
        category = "Jeux";
        Draw();
        await Task.Delay(2000);
        Snapshot(picture);
        window.Close();
        if (saved != null) File.WriteAllText(LastFile, saved); else File.Delete(LastFile);
    }

    // Essai sans clic : --test image.png compile les seuls Jeux (sans installer) et capture la fenetre
    async void Test(string picture) {
        var saved = File.Exists(LastFile) ? File.ReadAllText(LastFile) : null;
        var log = new List<string>();
        Select(new string[0]);
        category = "Tout";  // la liste entiere : avec la barre de defilement
        Draw();
        await Task.Delay(500);
        category = "Jeux";
        Draw();
        Find<Button>("All").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        log.Add("coches " + picked.Count + " / " + apps.Count);
        // un pack d'essai : enregistre, la selection changee, puis rechargee depuis la liste
        const string trial = "essai-automatique";
        Directory.CreateDirectory(PackFolder);
        Write(PackFile(trial), picked, false);
        Select(new string[0]);
        Draw();
        Find<ComboBox>("Packs").SelectedItem = trial;
        await Task.Delay(300);
        log.Add("pack recharge " + picked.Count);
        // l'option USB : les quatre applications a deux liaisons, avec puis sans Bluetooth
        var kept = usbOnly;
        SetUsb(false);
        Select(new[] { "Keyboard", "Air Mouse", "ShortCut", "Gamepad" });
        long withRadio = Estimate();
        SetUsb(true);
        log.Add("estimation " + Mo(withRadio) + " avec Bluetooth, " + Mo(Estimate()) + " en USB seul");
        log.Add(await Run(false));
        SetUsb(kept);
        log.Add(await Run(false));
        category = "Tout";
        Draw();
        log.Add("avec capture " + apps.Count(a => Pictures(a.Name).Count > 0) + ", carrousels " + turning.Count);
        category = "Jeux";
        Draw();
        await Task.Delay(5500);  // deux pas de carrousel
        var shown = Find<WrapPanel>("Cards");
        log.Add("colonnes " + (int)(shown.ActualWidth / shown.ItemWidth) + ", fenetre " + (int)window.ActualWidth);
        Snapshot(picture);
        File.WriteAllText(picture + ".txt", string.Join("\n", log));
        window.Close();
        File.Delete(PackFile(trial));
        if (saved != null) File.WriteAllText(LastFile, saved); else File.Delete(LastFile);
    }

    [STAThread]
    static void Main(string[] args) {
        var app = new Application();
        try {
            if (args.Length == 1 && args[0] == "--shortcut") { CreateShortcut(); return; }
            var installer = new Installer();
            if (args.Length == 2 && args[0] == "--test") installer.window.ContentRendered += (s, e) => installer.Test(args[1]);
            if (args.Length == 2 && args[0] == "--capture") installer.window.ContentRendered += (s, e) => installer.Capture(args[1]);
            app.Run(installer.window);
        } catch (Exception e) {
            MessageBox.Show(e.Message, "Zab-OS Installer", MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }
}
