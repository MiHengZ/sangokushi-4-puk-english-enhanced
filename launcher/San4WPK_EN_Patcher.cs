// San4WPK_EN_Patcher.cs
// Installs the English Enhanced Patch for Sangokushi IV with Power Up Kit (Steam).
//
// No original game file is changed. The patcher copies the launcher and the English folder into the game
// folder and makes English\San4WPK_EN.exe, an exact copy of the player's own San4WPK.exe. Only that copy
// loads English\ddraw.dll, which translates and extends the game while it runs.
//
// Build: see build_release.bat

using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

namespace San4Patcher
{
    // ------------------------------------------------------------------ installer
    static class Installer
    {
        public const string Version = "1.0";
        public const string LauncherName = "San4WPK_EN_Launcher.exe";
        const string Game = "San4WPK.exe", Copy = "English\\San4WPK_EN.exe";
        const string GameSha = "90b1718d7987b0d9489e81de973d15a9ed73ac3faa05d4082156b94708119303";      // Steam version, San4WPK.exe
        public static readonly string[] Files = { LauncherName, "README_EN.txt", "English\\ddraw.dll", "English\\San4_EN.dat" };
        static readonly string[] Made = { Copy, "San4WPK_EN_Launcher.ini", "English\\San4FullMap.ini", "English\\San4FullMap.log", "English\\San4Crash.log" };

        static string Hex(byte[] b) { StringBuilder s = new StringBuilder(); foreach (byte x in b) s.Append(x.ToString("x2")); return s.ToString(); }
        static string Sha(byte[] b) { using (SHA256 h = SHA256.Create()) return Hex(h.ComputeHash(b)); }

        public static string FindFile(string dir, string name)
        {
            foreach (string part in name.Split(new char[] { '\\' }))
            {
                string hit = null;
                if (Directory.Exists(dir))
                    foreach (string f in Directory.GetFileSystemEntries(dir))
                        if (string.Equals(Path.GetFileName(f), part, StringComparison.OrdinalIgnoreCase)) { hit = f; break; }
                if (hit == null) return null;
                dir = hit;
            }
            return dir;
        }
        public static string Local(string dir, string name) { return Path.Combine(dir, name.Replace('\\', Path.DirectorySeparatorChar)); }
        static bool SameFolder(string a, string b)
        {
            char[] end = new char[] { '\\', '/' };
            return string.Equals(Path.GetFullPath(a).TrimEnd(end), Path.GetFullPath(b).TrimEnd(end), StringComparison.OrdinalIgnoreCase);
        }

        public static void Install(string game, string here, Action<string> log)
        {
            log("English Enhanced Patch " + Version);
            byte[] exe = File.ReadAllBytes(FindFile(game, Game));
            if (Sha(exe) != GameSha)
                throw new Exception("San4WPK.exe is not the Steam version this patch was made for.\r\n" +
                                    "Use Steam's \"Verify integrity of game files\" and try again. If Steam updated the game,\r\n" +
                                    "please look for a newer patch. Nothing was changed.");
            log("San4WPK.exe: Steam version found.");
            foreach (string x in Files)
                if (!File.Exists(Local(here, x))) throw new Exception(x + " is missing. Unpack the whole zip file first. Nothing was changed.");
            Directory.CreateDirectory(Path.Combine(game, "English"));
            try
            {
                if (!SameFolder(game, here))
                    foreach (string x in Files) { File.Copy(Local(here, x), Local(game, x), true); log(x + "  OK"); }
                File.WriteAllBytes(Local(game, Copy), exe);
                File.SetLastWriteTimeUtc(Local(game, Copy), File.GetLastWriteTimeUtc(FindFile(game, Game)));   // the launcher compares both
                log(Copy + "  OK  (copy of your San4WPK.exe)");
            }
            catch (IOException e) { throw new Exception(e.Message + "\r\nIs the game or its launcher still open? Close it and press Install again."); }
            log("Installed.");
        }

        public static int Uninstall(string game, string here, Action<string> log)
        {
            List<string> names = new List<string>(Made);
            if (!SameFolder(game, here)) names.AddRange(Files);       // don't delete the patcher's own companions
            int n = 0;
            foreach (string x in names)
            {
                string f = FindFile(game, x);
                if (f == null) continue;
                try { File.Delete(f); }
                catch (Exception e) { throw new Exception(e.Message + "\r\nIs the game or its launcher still open? Close it and press Uninstall again."); }
                n++; log("Deleted " + x);
            }
            string en = FindFile(game, "English");
            if (en != null && Directory.GetFileSystemEntries(en).Length == 0) Directory.Delete(en);
            return n;
        }

        // Steam library folders that contain San4WPK
        public static string Detect(string here)
        {
            if (FindFile(here, "San4WPK.exe") != null) return here;
            List<string> roots = new List<string>();
            foreach (string key in new string[] { @"HKEY_CURRENT_USER\Software\Valve\Steam", @"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam", @"HKEY_LOCAL_MACHINE\SOFTWARE\Valve\Steam" })
            {
                foreach (string val in new string[] { "SteamPath", "InstallPath" })
                {
                    try { string v = Registry.GetValue(key, val, null) as string; if (!string.IsNullOrEmpty(v)) roots.Add(v.Replace('/', '\\')); }
                    catch { }
                }
            }
            List<string> libs = new List<string>();
            foreach (string r in roots)
            {
                libs.Add(r);
                string vdf = Path.Combine(r, @"steamapps\libraryfolders.vdf");
                if (!File.Exists(vdf)) continue;
                try
                {
                    foreach (string line in File.ReadAllLines(vdf))
                    {
                        string t = line.Trim();
                        if (!t.StartsWith("\"path\"", StringComparison.OrdinalIgnoreCase)) continue;
                        int a = t.IndexOf('"', 6), b = t.LastIndexOf('"');
                        if (a >= 0 && b > a) libs.Add(t.Substring(a + 1, b - a - 1).Replace(@"\\", @"\"));
                    }
                }
                catch { }
            }
            foreach (string l in libs)
            {
                string g = Path.Combine(l, @"steamapps\common\San4WPK");
                if (Directory.Exists(g) && FindFile(g, "San4WPK.exe") != null) return g;
            }
            return "";
        }
    }

    // ------------------------------------------------------------------ window
    sealed class PatcherForm : Form
    {
        readonly string here = AppDomain.CurrentDomain.BaseDirectory;
        readonly TextBox folder, logBox, optionBox;
        readonly Button browse, install, uninstall, close, copy;
        readonly Label optionLabel;

        public PatcherForm()
        {
            Text = "Romance of the Three Kingdoms IV with Power Up Kit - English Enhanced Patch " + Installer.Version;
            FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Tahoma", 8.25f);
            ClientSize = new Size(600, 430);
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }

            Label l1 = new Label(); l1.Text = "Game folder (the folder that contains San4WPK.exe):";
            l1.SetBounds(12, 12, 576, 16); Controls.Add(l1);
            folder = new TextBox(); folder.SetBounds(12, 30, 490, 22); Controls.Add(folder);
            browse = new Button(); browse.Text = "Browse..."; browse.SetBounds(508, 29, 80, 24); Controls.Add(browse);
            browse.Click += delegate { Browse(); };

            install = new Button(); install.Text = "Install"; install.SetBounds(12, 62, 100, 28); Controls.Add(install);
            uninstall = new Button(); uninstall.Text = "Uninstall"; uninstall.SetBounds(118, 62, 100, 28); Controls.Add(uninstall);
            close = new Button(); close.Text = "Close"; close.SetBounds(488, 62, 100, 28); Controls.Add(close);
            install.Click += delegate { Run(true); };
            uninstall.Click += delegate { Run(false); };
            close.Click += delegate { Close(); };

            logBox = new TextBox(); logBox.Multiline = true; logBox.ReadOnly = true; logBox.ScrollBars = ScrollBars.Vertical;
            logBox.BackColor = SystemColors.Window; logBox.SetBounds(12, 100, 576, 220); Controls.Add(logBox);

            optionLabel = new Label(); optionLabel.SetBounds(12, 330, 576, 44);
            optionLabel.Text = "After installing: in Steam, right-click the game > Properties > General > Launch Options,\r\n" +
                               "and paste this line (it is copied to the clipboard). Clear it again to go back to the original launcher.";
            Controls.Add(optionLabel);
            optionBox = new TextBox(); optionBox.ReadOnly = true; optionBox.SetBounds(12, 378, 490, 22); Controls.Add(optionBox);
            copy = new Button(); copy.Text = "Copy"; copy.SetBounds(508, 377, 80, 24); Controls.Add(copy);
            copy.Click += delegate { CopyLine(); };
            optionLabel.Enabled = optionBox.Enabled = copy.Enabled = false;

            folder.Text = Installer.Detect(here);
            Log(folder.Text.Length > 0 ? "Game found: " + folder.Text : "The game folder was not found automatically. Use Browse... to choose it.");
            foreach (string x in Installer.Files)
                if (!File.Exists(Installer.Local(here, x))) Log("Warning: " + x + " is missing. Unpack the whole zip file and start this program from there.");
        }

        void Browse()
        {
            using (FolderBrowserDialog d = new FolderBrowserDialog())
            {
                d.Description = "Choose the San4WPK game folder (it contains San4WPK.exe).";
                if (Directory.Exists(folder.Text)) d.SelectedPath = folder.Text;
                if (d.ShowDialog(this) == DialogResult.OK) folder.Text = d.SelectedPath;
            }
        }

        void Log(string s)
        {
            if (InvokeRequired) { BeginInvoke((MethodInvoker)delegate { Log(s); }); return; }
            logBox.AppendText(s + "\r\n");
        }

        void Busy(bool b)
        {
            install.Enabled = uninstall.Enabled = browse.Enabled = close.Enabled = folder.Enabled = !b;
            UseWaitCursor = b;
        }

        void Run(bool doInstall)
        {
            string game = folder.Text.Trim();
            if (!Directory.Exists(game) || Installer.FindFile(game, "San4WPK.exe") == null)
            {
                MessageBox.Show(this, "San4WPK.exe was not found in this folder.", Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (!doInstall && MessageBox.Show(this, "Remove the English version from this folder?\r\nThe original game files and your saves are not touched.",
                    Text, MessageBoxButtons.OKCancel, MessageBoxIcon.Question) != DialogResult.OK) return;
            Busy(true);
            Thread t = new Thread(delegate ()
            {
                string error = null; int removed = 0;
                try
                {
                    if (doInstall) Installer.Install(game, here, Log);
                    else removed = Installer.Uninstall(game, here, Log);
                }
                catch (Exception ex) { error = ex.Message; }
                BeginInvoke((MethodInvoker)delegate
                {
                    Busy(false);
                    if (error != null)
                    {
                        Log("Error: " + error);
                        MessageBox.Show(this, error, Text, MessageBoxButtons.OK, MessageBoxIcon.Error);
                    }
                    else if (doInstall) Done(game);
                    else
                    {
                        Log(removed + " files removed. Remember to clear the Launch Options in Steam.");
                        optionBox.Text = ""; optionLabel.Enabled = optionBox.Enabled = copy.Enabled = false;
                    }
                });
            });
            t.IsBackground = true;
            t.Start();
        }

        void Done(string game)
        {
            optionBox.Text = "\"" + Path.Combine(game, Installer.LauncherName) + "\" %command%";
            optionLabel.Enabled = optionBox.Enabled = copy.Enabled = true;
            CopyLine();
            Log("Done. The Launch Options line below is on the clipboard.");
            MessageBox.Show(this, "The English version is installed.\r\n\r\nLast step: in Steam, right-click the game > Properties > General >\r\n" +
                "Launch Options, and paste the line (already copied to the clipboard).", Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        void CopyLine()
        {
            if (optionBox.Text.Length == 0) return;
            try { Clipboard.SetText(optionBox.Text); } catch { }
        }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new PatcherForm());
        }
    }
}
