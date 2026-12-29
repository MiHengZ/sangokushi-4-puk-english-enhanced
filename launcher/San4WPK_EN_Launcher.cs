// San4WPK_EN_Launcher.cs
// Bilingual launcher for Sangokushi IV with Power Up Kit (Steam).
// It contains none of Koei Tecmo's artwork: the background and button
// bitmaps are read at runtime from the installed San4WPK_Launcher.exe.
//
// Build (done by build_launcher.bat):
//   csc /target:winexe /out:San4WPK_EN_Launcher.exe San4WPK_EN_Launcher.cs
//
// Japanese starts the untouched San4WPK.exe.  English starts English\San4WPK_EN.exe, an exact
// copy of the player's own San4WPK.exe that the launcher makes itself; it sits in its own
// folder with ddraw.dll, so only that copy ever loads the modifications.
//
// Settings are stored in San4WPK_EN_Launcher.ini next to the EXE:
//   [Launcher]
//   Language=en            (en or ja)

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

namespace San4Launcher
{
    static class Native
    {
        public const uint LOAD_LIBRARY_AS_DATAFILE = 0x00000002;
        public const uint LOAD_LIBRARY_AS_IMAGE_RESOURCE = 0x00000020;

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern IntPtr LoadLibraryEx(string lpFileName, IntPtr hFile, uint dwFlags);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool FreeLibrary(IntPtr hModule);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern IntPtr FindResource(IntPtr hModule, string lpName, IntPtr lpType);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "FindResourceW")]
        public static extern IntPtr FindResourceById(IntPtr hModule, IntPtr lpName, IntPtr lpType);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern IntPtr LoadResource(IntPtr hModule, IntPtr hResInfo);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern IntPtr LockResource(IntPtr hResData);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern uint SizeofResource(IntPtr hModule, IntPtr hResInfo);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        public static extern uint GetPrivateProfileString(string section, string key, string def,
            StringBuilder retVal, uint size, string filePath);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        public static extern bool WritePrivateProfileString(string section, string key, string val, string filePath);
    }

    // Reads RT_BITMAP resources out of another EXE without running it.
    sealed class ResourceSource : IDisposable
    {
        IntPtr module = IntPtr.Zero;

        public ResourceSource(string path)
        {
            if (File.Exists(path))
                module = Native.LoadLibraryEx(path, IntPtr.Zero,
                    Native.LOAD_LIBRARY_AS_DATAFILE | Native.LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        }

        public bool Ok { get { return module != IntPtr.Zero; } }

        public Bitmap GetBitmap(string name)
        {
            if (!Ok) return null;
            return FromResource(Native.FindResource(module, name, (IntPtr)2));
        }

        public Bitmap GetBitmap(int id)
        {
            if (!Ok) return null;
            return FromResource(Native.FindResourceById(module, (IntPtr)id, (IntPtr)2));
        }

        Bitmap FromResource(IntPtr hRes)
        {
            if (hRes == IntPtr.Zero) return null;
            IntPtr hData = Native.LoadResource(module, hRes);
            if (hData == IntPtr.Zero) return null;
            IntPtr p = Native.LockResource(hData);
            int size = (int)Native.SizeofResource(module, hRes);
            if (p == IntPtr.Zero || size < 40) return null;
            byte[] dib = new byte[size];
            Marshal.Copy(p, dib, 0, size);

            // Rebuild a .bmp file: BITMAPFILEHEADER + the DIB from the resource.
            int headerSize = BitConverter.ToInt32(dib, 0);
            int bitCount = BitConverter.ToInt16(dib, 14);
            int compression = headerSize >= 20 ? BitConverter.ToInt32(dib, 16) : 0;
            int clrUsed = headerSize >= 36 ? BitConverter.ToInt32(dib, 32) : 0;
            int palette = clrUsed != 0 ? clrUsed : (bitCount <= 8 ? (1 << bitCount) : 0);
            int masks = (compression == 3 && headerSize == 40) ? 12 : 0;
            int offBits = 14 + headerSize + masks + palette * 4;

            byte[] file = new byte[14 + size];
            file[0] = (byte)'B'; file[1] = (byte)'M';
            BitConverter.GetBytes(file.Length).CopyTo(file, 2);
            BitConverter.GetBytes(offBits).CopyTo(file, 10);
            Buffer.BlockCopy(dib, 0, file, 14, size);
            try
            {
                using (MemoryStream ms = new MemoryStream(file))
                using (Bitmap tmp = new Bitmap(ms))
                {
                    Bitmap copy = new Bitmap(tmp.Width, tmp.Height, PixelFormat.Format32bppArgb);
                    using (Graphics g = Graphics.FromImage(copy)) g.DrawImage(tmp, 0, 0, tmp.Width, tmp.Height);
                    return copy;
                }
            }
            catch { return null; }
        }

        public void Dispose()
        {
            if (module != IntPtr.Zero) { Native.FreeLibrary(module); module = IntPtr.Zero; }
        }
    }

    enum Lang { Japanese, English }

    // A button that draws one of four state images: Up, Hover (Focus), Down, Disabled.
    sealed class ImageButton : Control
    {
        public Bitmap ImgUp, ImgHover, ImgDown, ImgDisabled;
        bool hover, pressed;

        public ImageButton()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.UserPaint | ControlStyles.ResizeRedraw | ControlStyles.Selectable, true);
            // Clicks are raised by OnMouseUp/OnKeyDown below, not by the standard handling.
            SetStyle(ControlStyles.StandardClick | ControlStyles.StandardDoubleClick, false);
            Cursor = Cursors.Hand;
            TabStop = true;
        }

        public void SetImages(Bitmap up, Bitmap hov, Bitmap down, Bitmap dis)
        {
            ImgUp = up; ImgHover = hov; ImgDown = down; ImgDisabled = dis;
            if (up != null) Size = up.Size;
            Invalidate();
        }

        protected override void OnMouseEnter(EventArgs e) { hover = true; Invalidate(); base.OnMouseEnter(e); }
        protected override void OnMouseLeave(EventArgs e) { hover = false; pressed = false; Invalidate(); base.OnMouseLeave(e); }
        protected override void OnGotFocus(EventArgs e) { Invalidate(); base.OnGotFocus(e); }
        protected override void OnLostFocus(EventArgs e) { Invalidate(); base.OnLostFocus(e); }

        protected override void OnMouseDown(MouseEventArgs e)
        {
            if (e.Button == MouseButtons.Left) { pressed = true; Focus(); Invalidate(); }
            base.OnMouseDown(e);
        }

        protected override void OnMouseUp(MouseEventArgs e)
        {
            bool fire = pressed && ClientRectangle.Contains(e.Location);
            pressed = false; Invalidate();
            base.OnMouseUp(e);
            if (fire) OnClick(EventArgs.Empty);
        }

        protected override void OnClick(EventArgs e)
        {
            // Clicks are raised from OnMouseUp / keyboard only.
            if (Enabled) base.OnClick(e);
        }

        protected override bool IsInputKey(Keys keyData)
        {
            return keyData == Keys.Enter || keyData == Keys.Space || base.IsInputKey(keyData);
        }

        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Enter || e.KeyCode == Keys.Space) { e.Handled = true; OnClick(EventArgs.Empty); }
            base.OnKeyDown(e);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Bitmap img = ImgUp;
            if (!Enabled) img = ImgDisabled ?? ImgUp;
            else if (pressed) img = ImgDown ?? ImgUp;
            else if (hover || Focused) img = ImgHover ?? ImgUp;
            if (img != null) e.Graphics.DrawImageUnscaled(img, 0, 0);
            else e.Graphics.Clear(Color.DimGray);
        }
    }

    // Settings of the English version, with the key that changes each of them in the game.
    // Everything is stored in English\San4FullMap.ini, which the game reads when it starts.
    sealed class SettingsForm : Form
    {
        static readonly Color Paper = Color.FromArgb(240, 230, 205), Gold = Color.FromArgb(222, 178, 92), Dim = Color.FromArgb(196, 180, 150);
        static readonly int[,] Sizes = {
            { 1280, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 },
            { 1280, 800 }, { 1536, 960 }, { 1920, 1200 }, { 2304, 1440 },
            { 1152, 960 }, { 1536, 1280 }, { 2304, 1920 } };

        readonly string ini;
        readonly ComboBox full, size, picture, output, sound, menus, windows, battle, duel, messages, zoom, camera, panel, dragons;
        readonly Font plain = new Font("Segoe UI", 12f, FontStyle.Regular, GraphicsUnit.Pixel);
        readonly Font bold = new Font("Segoe UI", 12f, FontStyle.Bold, GraphicsUnit.Pixel);
        int y = 16, tab;

        public SettingsForm(string iniPath, Bitmap[] ok, Bitmap[] cancel)
        {
            ini = iniPath;
            Text = "Settings - English version";
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = MinimizeBox = false;
            ShowInTaskbar = false;
            StartPosition = FormStartPosition.CenterParent;
            AutoScaleMode = AutoScaleMode.None;
            BackColor = Color.FromArgb(23, 14, 11);
            ForeColor = Paper;
            Font = plain;
            KeyPreview = true;

            Header("Screen", "Key in the game");
            full = Row("Start in", "F11 or Alt+Enter", "Window", "Full screen");
            size = Row("Window size", "Shift+F9 (shape)", SizeNames());
            picture = Row("Picture scaling", "Shift+F11", "Crisp - fills the screen", "Pixel perfect - whole steps", "Blended edges");
            menus = Row("Menus and battles", "(only here)", "Enlarged", "Same scale as the whole map");
            windows = Row("Windows and panels", "F8 on the map", Scales());
            battle = Row("Battlefield", "F8 in a battle", Scales());
            duel = Row("Duels", "F8 in a duel", Scales());
            messages = Row("Info messages", "(only here)", "Shown when a mode changes", "Hidden");
            y += 8;
            Header("Strategy map", "Key in the game");
            zoom = Row("Zoom", "Mouse wheel or F9", "Whole map", "Full width (wide screens)", "Original view, large", "Original view, small");
            camera = Row("Camera speed", "W A S D", "Slow", "Normal", "Fast");
            panel = Row("Map panel", "Drag it with the mouse", "Where you left it", "Back to the top right corner");
            dragons = Row("Dragon animation", "Mouse click", "A click skips it", "Always plays to the end");
            y += 8;
            Header("Graphics and sound output", "");
            output = Row("Graphics", "(only here)", "Direct3D 11 - overlays, recording", "Direct3D 9", "Classic Windows (GDI)");
            sound = Row("Sound", "(only here)", "Modern (WASAPI)", "Classic Windows");
            y += 8;
            Header("Other keys", "");
            Note("Esc", "Close the game (it asks first). During the intro film: skip it.");
            Note("Right click", "Close the open window or cancel, as in the original game.");
            Note("Mouse wheel, W A S D", "Scroll an open list (the wheel up and down only).");
            Note("Map edge", "Click it to scroll, as in the original game.");

            y += 12;
            ClientSize = new Size(560, y + ok[0].Height + 16);
            AddButton(ok, 44, delegate { Save(); Close(); });
            AddButton(cancel, 560 - 44 - cancel[0].Width, delegate { Close(); });

            full.SelectedIndex = Get("Fullscreen", 0) != 0 ? 1 : 0;
            int w = Get("NewWidth", 0), h = Get("NewHeight", 0);
            size.SelectedIndex = 0;
            for (int i = 0; i < Sizes.GetLength(0); i++) if (Sizes[i, 0] == w && Sizes[i, 1] == h) size.SelectedIndex = i + 1;
            Select(picture, Get("Mode", 0));
            Select(output, (Get("Direct3D", 1) + 2) % 3);        // 1, 2, 0
            Select(sound, Get("Sound", 1) != 0 ? 0 : 1);
            menus.SelectedIndex = Get("AutoZoom", 1) != 0 ? 0 : 1;
            SelectScale(windows, "Interface"); SelectScale(battle, "Battle"); SelectScale(duel, "Duel");
            int z = Get("View", -1);
            if (z < 0) { z = Get("Zoom", 0); if (z > 0) z++; }
            Select(zoom, z);
            Select(camera, Get("CameraSpeed", 1));
            Select(messages, Get("Messages", 1) != 0 ? 0 : 1);
            Select(dragons, Get("SkipDragons", 1) != 0 ? 0 : 1);
            panel.SelectedIndex = 0;
        }

        static string[] SizeNames()
        {
            List<string> n = new List<string>();
            n.Add("As you left it");
            for (int i = 0; i < Sizes.GetLength(0); i++)
            {
                int w = Sizes[i, 0], h = Sizes[i, 1];
                n.Add(w + " x " + h + (w * 9 == h * 16 ? "  (16:9)" : w * 10 == h * 16 ? "  (16:10)" : "  (whole map)"));
            }
            return n.ToArray();
        }

        // Sizes in percent of the original picture; 0 = the game chooses what fits the screen.
        static string[] Scales()
        {
            List<string> n = new List<string>();
            n.Add("Automatic");
            for (int v = 100; v <= 600; v += 50) n.Add((v / 100) + (v % 100 != 0 ? ".5" : "") + " x");
            return n.ToArray();
        }
        readonly Dictionary<string, int> odd = new Dictionary<string, int>();      // sizes that are not in the list stay as they are
        void SelectScale(ComboBox c, string key)
        {
            int v = Get(key, 0);
            if (v <= 0) { c.SelectedIndex = 0; return; }
            if (v % 50 == 0 && v >= 100 && v <= 600) { c.SelectedIndex = (v - 50) / 50; return; }
            odd[key] = v; c.Items.Add("As you left it"); c.SelectedIndex = c.Items.Count - 1;
        }
        void SetScale(ComboBox c, string key)
        {
            int i = c.SelectedIndex;
            Set(key, i == 0 ? 0 : i > 11 ? odd[key] : 50 + 50 * i);
        }

        static void Select(ComboBox c, int i) { c.SelectedIndex = i >= 0 && i < c.Items.Count ? i : 0; }

        Label Put(string text, int x, int w, Font f, Color c)
        {
            Label l = new Label();
            l.Text = text; l.Font = f; l.ForeColor = c; l.AutoSize = false;
            l.TextAlign = ContentAlignment.MiddleLeft;
            l.SetBounds(x, y, w, 22);
            Controls.Add(l);
            return l;
        }

        void Header(string left, string right)
        {
            Put(left, 20, 340, bold, Gold);
            if (right != "") Put(right, 392, 150, bold, Gold);
            y += 23;
            Panel line = new Panel();
            line.BackColor = Color.FromArgb(110, 78, 34);
            line.SetBounds(20, y, 520, 1);
            Controls.Add(line);
            y += 7;
        }

        ComboBox Row(string name, string key, params string[] choices)
        {
            Put(name, 20, 130, plain, Paper);
            Put(key, 392, 150, plain, Dim);
            ComboBox c = new ComboBox();
            c.DropDownStyle = ComboBoxStyle.DropDownList;
            c.Items.AddRange(choices);
            c.MaxDropDownItems = 12;
            c.SetBounds(156, y, 220, 22);
            c.TabIndex = tab++;
            c.AccessibleName = name;
            Controls.Add(c);
            y += 30;
            return c;
        }

        void Note(string key, string text)
        {
            Put(key, 20, 130, plain, Paper);
            Put(text, 156, 390, plain, Dim);
            y += 22;
        }

        void AddButton(Bitmap[] img, int x, EventHandler action)
        {
            ImageButton b = new ImageButton();
            b.SetImages(img[0], img[1], img[2], img[3]);
            b.Location = new Point(x, y);
            b.TabIndex = tab++;
            b.Click += action;
            Controls.Add(b);
        }

        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Escape) { e.Handled = true; Close(); }
            base.OnKeyDown(e);
        }

        int Get(string key, int def)
        {
            StringBuilder sb = new StringBuilder(64);
            Native.GetPrivateProfileString("Window", key, "", sb, (uint)sb.Capacity, ini);
            int v;
            return int.TryParse(sb.ToString().Trim(), out v) ? v : def;
        }

        bool Set(string key, int value)
        {
            return Native.WritePrivateProfileString("Window", key, value.ToString(CultureInfo.InvariantCulture), ini);
        }

        void Save()
        {
            bool good = Set("Fullscreen", full.SelectedIndex);
            Set("NewWidth", size.SelectedIndex > 0 ? Sizes[size.SelectedIndex - 1, 0] : 0);
            Set("NewHeight", size.SelectedIndex > 0 ? Sizes[size.SelectedIndex - 1, 1] : 0);
            Set("Mode", picture.SelectedIndex);
            Set("Direct3D", (output.SelectedIndex + 1) % 3);
            Set("Sound", sound.SelectedIndex == 0 ? 1 : 0);
            Set("AutoZoom", menus.SelectedIndex == 0 ? 1 : 0);
            SetScale(windows, "Interface"); SetScale(battle, "Battle"); SetScale(duel, "Duel");
            Set("View", zoom.SelectedIndex);
            Set("CameraSpeed", camera.SelectedIndex);
            Set("Messages", messages.SelectedIndex == 0 ? 1 : 0);
            Set("SkipDragons", dragons.SelectedIndex == 0 ? 1 : 0);
            if (panel.SelectedIndex == 1)
                for (int i = 0; i < 4; i++)
                {
                    Native.WritePrivateProfileString("Window", "Panel" + i + "X", null, ini);
                    Native.WritePrivateProfileString("Window", "Panel" + i + "Y", null, ini);
                }
            if (!good) MessageBox.Show(this, "The settings could not be saved:\n" + ini, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
    }

    sealed class LauncherForm : Form
    {
        const string LINK_REGISTER = "http://www.gamecity.ne.jp/member/steam/index.htm";
        const string LINK_SUPPORT = "http://www.gamecity.ne.jp/support/";
        const string LINK_SURVEY = "http://www.gamecity.ne.jp/member/steam/enquete.htm";
        const string LINK_MYGC = "https://my.gamecity.ne.jp/appmygc/MyGCLogin";

        const string LINK_GITHUB = "https://github.com/MiHengZ/sangokushi-4-puk-english-enhanced";

        // Japanese title: 三國志Ⅳ with パワーアップキット
        const string TITLE_JA = "三國志Ⅳ with パワーアップキット";
        const string TITLE_EN = "Romance of the Three Kingdoms IV with Power Up Kit";
        const string LANG_JA = "日本語"; // 日本語

        class ButtonDef
        {
            public string Res; public int Y = -1; public int YEn = -1;   // below 0: not on that side
            public string English; public EventHandler Action;
            public ImageButton Control;
            public Bitmap[] Ja; public Bitmap[] En;
        }

        readonly string baseDir;
        readonly string iniPath;
        readonly List<ButtonDef> buttons = new List<ButtonDef>();
        readonly ComboBox langBox;
        Lang lang;
        Process game;

        public LauncherForm()
        {
            baseDir = AppDomain.CurrentDomain.BaseDirectory;
            iniPath = Path.Combine(baseDir, "San4WPK_EN_Launcher.ini");
            RemoveOldFullMap();

            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            AutoScaleMode = AutoScaleMode.None;
            ClientSize = new Size(620, 400);
            BackColor = Color.FromArgb(23, 14, 11);
            KeyPreview = true;

            string koeiLauncher = Path.Combine(baseDir, "San4WPK_Launcher.exe");
            try { Icon = Icon.ExtractAssociatedIcon(koeiLauncher); } catch { }

            // Positions as in Koei's launcher.  The English side leaves out Koei's registration, survey
            // and My GAMECITY links; its Support button links to the project's GitHub page.
            buttons.Add(new ButtonDef { Res = "GAME", Y = 34, YEn = 34, English = "Start Game", Action = StartGame });
            buttons.Add(new ButtonDef { Res = "README", YEn = 94, English = "Settings", Action = OpenSettings });
            buttons.Add(new ButtonDef { Res = "README", Y = 94, YEn = 128, English = "Read Me First", Action = OpenReadme });
            buttons.Add(new ButtonDef { Res = "LINK", Y = 128, English = "Online Registration", Action = delegate { OpenUrl(LINK_REGISTER); } });
            buttons.Add(new ButtonDef { Res = "MANUAL", Y = 162, YEn = 162, English = "Manual", Action = delegate { OpenFile("San4WPK.pdf"); } });
            buttons.Add(new ButtonDef { Res = "QUERY", Y = 196, YEn = 196, English = "GitHub", Action = delegate { OpenUrl(lang == Lang.English ? LINK_GITHUB : LINK_SUPPORT); } });
            buttons.Add(new ButtonDef { Res = "LINKEN", Y = 230, English = "Survey", Action = delegate { OpenUrl(LINK_SURVEY); } });
            buttons.Add(new ButtonDef { Res = "LINKMG", Y = 264, English = "My GAMECITY", Action = delegate { OpenUrl(LINK_MYGC); } });
            buttons.Add(new ButtonDef { Res = "EXIT", Y = 304, YEn = 236, English = "Exit", Action = delegate { Close(); } });

            using (ResourceSource src = new ResourceSource(koeiLauncher))
            {
                Bitmap bg = src.GetBitmap(200);
                if (bg != null) { BackgroundImage = bg; BackgroundImageLayout = ImageLayout.None; }

                foreach (ButtonDef b in buttons)
                {
                    b.Ja = new Bitmap[4];
                    string[] suffix = { "U", "F", "D", "X" };
                    for (int i = 0; i < 4; i++) b.Ja[i] = src.GetBitmap(b.Res + suffix[i]);
                    if (b.Ja[0] == null)
                    {
                        // Koei launcher not found: draw plain fallback buttons.
                        int h = b.Res == "GAME" ? 46 : 26;
                        for (int i = 0; i < 4; i++) b.Ja[i] = PlainButton(222, h, i);
                    }
                    for (int i = 0; i < 4; i++) if (b.Ja[i] == null) b.Ja[i] = b.Ja[0];
                    b.En = new Bitmap[4];
                    for (int i = 0; i < 4; i++) b.En[i] = RelabelButton(b.Ja[i], b.English, i == 3);

                    ImageButton c = new ImageButton();
                    c.Location = new Point(376, b.Y);
                    c.Size = b.Ja[0].Size;
                    c.Click += b.Action;
                    b.Control = c;
                    Controls.Add(c);
                }
            }

            langBox = new ComboBox();
            langBox.DropDownStyle = ComboBoxStyle.DropDownList;
            langBox.Items.Add(LANG_JA);
            langBox.Items.Add("English");
            langBox.Location = new Point(376, 6);
            langBox.Width = 222;
            langBox.TabIndex = 0;
            Controls.Add(langBox);
            for (int i = 0; i < buttons.Count; i++) buttons[i].Control.TabIndex = i + 1;

            lang = LoadLanguage();
            langBox.SelectedIndex = lang == Lang.English ? 1 : 0;
            langBox.SelectedIndexChanged += delegate
            {
                lang = langBox.SelectedIndex == 1 ? Lang.English : Lang.Japanese;
                WriteIni("Language", lang == Lang.English ? "en" : "ja");
                ApplyLanguage();
            };
            ApplyLanguage();

            Shown += delegate { buttons[0].Control.Focus(); };
        }

        protected override void OnKeyDown(KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Escape) { e.Handled = true; Close(); }
            base.OnKeyDown(e);
        }

        void ApplyLanguage()
        {
            Text = lang == Lang.English ? TITLE_EN : TITLE_JA;
            foreach (ButtonDef b in buttons)
            {
                Bitmap[] s = lang == Lang.English ? b.En : b.Ja;
                b.Control.SetImages(s[0], s[1], s[2], s[3]);
                b.Control.Top = lang == Lang.English ? b.YEn : b.Y;
                b.Control.Visible = (lang == Lang.English ? b.YEn : b.Y) >= 0;
            }
        }

        // ---------- images ----------

        // Erases the Japanese caption by blending each row between the left and
        // right edges of the button face, then draws the English caption.
        static Bitmap RelabelButton(Bitmap src, string text, bool disabled)
        {
            int w = src.Width, h = src.Height;
            Bitmap dst = new Bitmap(src);
            int left = h > 30 ? 9 : 6; // first column of the button face (inside the gold frame)
            int right = w - 1 - left;
            for (int y = 0; y < h; y++)
            {
                Color a = src.GetPixel(left, y), b = src.GetPixel(right, y);
                for (int x = left + 1; x < right; x++)
                {
                    float t = (float)(x - left) / (right - left);
                    dst.SetPixel(x, y, Color.FromArgb(
                        (int)Math.Round(a.R + (b.R - a.R) * t),
                        (int)Math.Round(a.G + (b.G - a.G) * t),
                        (int)Math.Round(a.B + (b.B - a.B) * t)));
                }
            }
            using (Graphics g = Graphics.FromImage(dst))
            {
                g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
                g.SmoothingMode = SmoothingMode.AntiAlias;
                float size = h > 30 ? 24f : 15f;
                Font font = MakeFont(size);
                // Shrink if a caption would not fit.
                while (g.MeasureString(text, font).Width > w - 2 * left - 8 && size > 8f)
                {
                    font.Dispose(); size -= 1f; font = MakeFont(size);
                }
                using (font)
                using (StringFormat sf = new StringFormat())
                using (SolidBrush br = new SolidBrush(disabled ? Color.FromArgb(90, 88, 84) : Color.FromArgb(32, 20, 10)))
                {
                    sf.Alignment = StringAlignment.Center;
                    sf.LineAlignment = StringAlignment.Center;
                    RectangleF r = new RectangleF(0, h > 30 ? 0 : -1, w, h - (h > 30 ? 0 : 1));
                    g.DrawString(text, font, br, r, sf);
                }
            }
            return dst;
        }

        static Font MakeFont(float px)
        {
            string[] families = { "Times New Roman", "Georgia", "Segoe UI" };
            foreach (string f in families)
            {
                try
                {
                    Font font = new Font(f, px, FontStyle.Bold, GraphicsUnit.Pixel);
                    if (font.Name == f) return font;
                    font.Dispose();
                }
                catch { }
            }
            return new Font(FontFamily.GenericSerif, px, FontStyle.Bold, GraphicsUnit.Pixel);
        }

        static Bitmap PlainButton(int w, int h, int state)
        {
            Color top, bottom;
            switch (state)
            {
                case 1: top = Color.FromArgb(255, 220, 90); bottom = Color.FromArgb(240, 180, 20); break;
                case 2: top = Color.FromArgb(255, 180, 40); bottom = Color.FromArgb(250, 150, 0); break;
                case 3: top = Color.FromArgb(150, 148, 144); bottom = Color.FromArgb(120, 118, 114); break;
                default: top = Color.FromArgb(240, 238, 222); bottom = Color.FromArgb(224, 220, 175); break;
            }
            Bitmap bmp = new Bitmap(w, h);
            using (Graphics g = Graphics.FromImage(bmp))
            using (LinearGradientBrush br = new LinearGradientBrush(new Rectangle(0, 0, w, h), top, bottom, 90f))
            using (Pen pen = new Pen(Color.FromArgb(190, 130, 20), 2f))
            {
                g.FillRectangle(br, 0, 0, w, h);
                g.DrawRectangle(pen, 1, 1, w - 2, h - 2);
            }
            return bmp;
        }

        // ---------- settings ----------

        string ReadIni(string key, string def)
        {
            StringBuilder sb = new StringBuilder(512);
            Native.GetPrivateProfileString("Launcher", key, def, sb, (uint)sb.Capacity, iniPath);
            return sb.ToString().Trim();
        }

        void WriteIni(string key, string value)
        {
            try { Native.WritePrivateProfileString("Launcher", key, value, iniPath); } catch { }
        }

        Lang LoadLanguage()
        {
            string v = ReadIni("Language", "").ToLowerInvariant();
            if (v == "ja" || v == "jp" || v == "japanese") return Lang.Japanese;
            if (v == "en" || v == "english") return Lang.English;
            return CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "ja" ? Lang.Japanese : Lang.English;
        }

        // ---------- actions ----------

        void StartGame(object sender, EventArgs e)
        {
            string path = Path.Combine(baseDir, "San4WPK.exe");
            if (!File.Exists(path))
            {
                Message((lang == Lang.English ? "The game program was not found:\n" : "ゲーム本体が見つかりません。\n") + path);
                return;
            }
            try
            {
                if (lang == Lang.English) path = PrepareEnglish(path);
                ProcessStartInfo psi = new ProcessStartInfo(path);
                psi.WorkingDirectory = baseDir;         // the game looks for its files in the current folder
                psi.UseShellExecute = false;
                game = Process.Start(psi);
            }
            catch (Exception ex)
            {
                Message(ex.Message);
                return;
            }
            // Stay alive (hidden) until the game closes, so Steam keeps counting play time.
            Hide();
            Thread t = new Thread(WaitForGame);
            t.IsBackground = true;
            t.Start();
        }

        // Makes (or, after a Steam update, renews) the English side's own copy of the game program.
        string PrepareEnglish(string original)
        {
            string dir = Path.Combine(baseDir, "English"), copy = Path.Combine(dir, "San4WPK_EN.exe");
            if (!File.Exists(Path.Combine(dir, "ddraw.dll")))
                throw new FileNotFoundException("English\\ddraw.dll is missing from the game folder. Please copy the English files again.");
            FileInfo a = new FileInfo(original), b = new FileInfo(copy);
            if (!b.Exists || a.Length != b.Length || a.LastWriteTimeUtc != b.LastWriteTimeUtc)
            {
                if (b.Exists) b.IsReadOnly = false;
                File.Copy(original, copy, true);
                File.SetLastWriteTimeUtc(copy, a.LastWriteTimeUtc);
            }
            return copy;
        }

        // Earlier versions of the full map (1.0 - 1.1) sat next to San4WPK.exe and changed the Japanese
        // game too.  Take that back: remove our ddraw.dll, move its settings to the English side and
        // restore the compatibility setting that Steam makes for the game.
        void RemoveOldFullMap()
        {
            try
            {
                string old = Path.Combine(baseDir, "ddraw.dll");
                if (!File.Exists(old) || Encoding.ASCII.GetString(File.ReadAllBytes(old)).IndexOf("San4 Full Map", StringComparison.Ordinal) < 0) return;
                File.Delete(old);
                string dir = Path.Combine(baseDir, "English"), ini = Path.Combine(baseDir, "San4FullMap.ini"), log = Path.Combine(baseDir, "San4FullMap.log");
                if (File.Exists(ini))
                {
                    string to = Path.Combine(dir, "San4FullMap.ini");
                    if (Directory.Exists(dir) && !File.Exists(to)) File.Move(ini, to); else File.Delete(ini);
                }
                if (File.Exists(log)) File.Delete(log);
                using (RegistryKey k = Registry.CurrentUser.CreateSubKey(@"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"))
                {
                    string name = Path.Combine(baseDir, "San4WPK.exe");
                    if (k != null && k.GetValue(name) == null) k.SetValue(name, "~ 256COLOR DWM8And16BitMitigation");
                }
            }
            catch (Exception ex)
            {
                MessageBox.Show("The earlier full map add-on could not be removed from the Japanese game:\n" + ex.Message, TITLE_EN, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
        }

        void WaitForGame()
        {
            try { if (game != null) game.WaitForExit(); } catch { }
            try { BeginInvoke((MethodInvoker)delegate { Close(); }); } catch { }
        }

        void OpenSettings(object sender, EventArgs e)
        {
            string dir = Path.Combine(baseDir, "English");
            if (!Directory.Exists(dir)) { Message("The English folder is missing from the game folder. Please copy the English files again."); return; }
            Bitmap[] blank = buttons[buttons.Count - 1].Ja;
            using (SettingsForm f = new SettingsForm(Path.Combine(dir, "San4FullMap.ini"), StateImages(blank, "OK"), StateImages(blank, "Cancel")))
            {
                f.Icon = Icon;
                f.ShowDialog(this);
            }
        }

        static Bitmap[] StateImages(Bitmap[] blank, string text)
        {
            Bitmap[] r = new Bitmap[4];
            for (int i = 0; i < 4; i++) r[i] = RelabelButton(blank[i], text, i == 3);
            return r;
        }

        void OpenReadme(object sender, EventArgs e)
        {
            if (lang == Lang.English)
            {
                string en = "README_EN.txt";
                if (File.Exists(Path.Combine(baseDir, en))) { OpenFile(en); return; }
            }
            OpenFile("Readme.txt");
        }

        void OpenFile(string name)
        {
            string path = Path.Combine(baseDir, name);
            if (!File.Exists(path))
            {
                Message(lang == Lang.English
                    ? "File not found:\n" + path
                    : "ファイルが見つかりません。\n" + path);
                return;
            }
            Shell(path);
        }

        void OpenUrl(string url) { Shell(url); }

        void Shell(string target)
        {
            try
            {
                ProcessStartInfo psi = new ProcessStartInfo(target);
                psi.UseShellExecute = true;
                Process.Start(psi);
            }
            catch (Exception ex) { Message(ex.Message); }
        }

        void Message(string text)
        {
            MessageBox.Show(this, text, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
        }
    }

    static class Program
    {
        [STAThread]
        static void Main(string[] args)
        {
            // Steam passes the original command (%command%) as arguments; they are ignored.
            bool created;
            using (Mutex m = new Mutex(true, "San4WPK_EN_Launcher_SingleInstance", out created))
            {
                if (!created) return;
                Application.EnableVisualStyles();
                Application.SetCompatibleTextRenderingDefault(false);
                Application.Run(new LauncherForm());
            }
        }
    }
}
