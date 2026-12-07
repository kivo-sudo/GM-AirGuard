// Hava Monitörü - Windows istemcisi
// ESP32 hava kalitesi cihazını yerel ağda bulur ve cihazın kendi web panelini
// ayrı bir uygulama penceresinde (Microsoft Edge --app modu) açar.
// Derleme: build.ps1 (.NET Framework 4.x csc.exe, ek indirme gerekmez)

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly: System.Reflection.AssemblyTitle("Hava Monitörü")]
[assembly: System.Reflection.AssemblyProduct("Hava Monitörü")]
[assembly: System.Reflection.AssemblyVersion("1.5.1.0")]
[assembly: System.Reflection.AssemblyFileVersion("1.5.1.0")]

namespace HavaMonitor
{
    class Device
    {
        public string Host;   // IP veya .local adı
        public string Name;
        public string Fw;
        public string Status;
        public override string ToString()
        {
            string s = Name ?? "Cihaz";
            s += "  —  " + Host;
            if (!string.IsNullOrEmpty(Fw)) s += "  (v" + Fw + ")";
            if (!string.IsNullOrEmpty(Status)) s += "  [" + Status + "]";
            return s;
        }
    }

    static class Probe
    {
        static string JsonStr(string json, string key)
        {
            // "anahtar":"değer" (iki nokta çevresinde boşluk olabilir)
            var m = System.Text.RegularExpressions.Regex.Match(json,
                "\"" + System.Text.RegularExpressions.Regex.Escape(key) + "\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            return m.Success ? System.Text.RegularExpressions.Regex.Unescape(m.Groups[1].Value) : null;
        }

        // Cihaz ise /api/status JSON'u döner (name, fw, mdns alanları içerir)
        public static Device Try(string host, int timeoutMs)
        {
            try
            {
                var req = (HttpWebRequest)WebRequest.Create("http://" + host + "/api/status");
                req.Timeout = timeoutMs;
                req.ReadWriteTimeout = timeoutMs;
                req.Proxy = null;
                req.KeepAlive = false;
                using (var resp = (HttpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream()))
                {
                    string j = sr.ReadToEnd();
                    if (j.IndexOf("\"mdns\"", StringComparison.Ordinal) < 0 ||
                        j.IndexOf("\"fw\"", StringComparison.Ordinal) < 0) return null;
                    return new Device
                    {
                        Host = host,
                        Name = JsonStr(j, "name"),
                        Fw = JsonStr(j, "fw"),
                        Status = JsonStr(j, "durum") ?? JsonStr(j, "status")
                    };
                }
            }
            catch { return null; }
        }

        public static List<string> LocalSubnets()
        {
            var list = new List<string>();
            foreach (var ni in NetworkInterface.GetAllNetworkInterfaces())
            {
                if (ni.OperationalStatus != OperationalStatus.Up) continue;
                if (ni.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                foreach (var ua in ni.GetIPProperties().UnicastAddresses)
                {
                    if (ua.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                    var b = ua.Address.GetAddressBytes();
                    bool priv = b[0] == 10 || (b[0] == 172 && b[1] >= 16 && b[1] <= 31) || (b[0] == 192 && b[1] == 168);
                    if (!priv) continue;
                    string pfx = b[0] + "." + b[1] + "." + b[2] + ".";
                    if (!list.Contains(pfx)) list.Add(pfx);
                }
            }
            return list;
        }
    }

    class MainForm : Form
    {
        readonly ListBox lst = new ListBox();
        readonly TextBox txtIp = new TextBox();
        readonly Button btnScan = new Button();
        readonly Button btnOpen = new Button();
        readonly Button btnManual = new Button();
        readonly Label lblStatus = new Label();
        readonly ProgressBar bar = new ProgressBar();
        readonly string cfgDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "HavaMonitor");
        string CfgFile { get { return Path.Combine(cfgDir, "son_cihaz.txt"); } }
        string CloudFile { get { return Path.Combine(cfgDir, "bulut_adresi.txt"); } }
        readonly TextBox txtCloud = new TextBox();
        readonly Button btnCloud = new Button();

        string ReadFile(string f)
        {
            try { return File.Exists(f) ? File.ReadAllText(f).Trim() : null; } catch { return null; }
        }

        void OpenCloud()
        {
            string u = txtCloud.Text.Trim();
            if (u.Length == 0 || u.Contains("<")) { SetStatus("Bulut panel adresini yazın (CIHAZ_BILGILERI.txt içinde: https://...web.app)."); return; }
            if (!u.StartsWith("http://") && !u.StartsWith("https://")) u = "https://" + u;
            try { Directory.CreateDirectory(cfgDir); File.WriteAllText(CloudFile, u); } catch { }
            txtCloud.Text = u;
            OpenUrl(u);
        }
        volatile bool scanning;

        static readonly Color Bg = Color.FromArgb(9, 10, 12);
        static readonly Color Card = Color.FromArgb(17, 19, 23);
        static readonly Color Accent = Color.FromArgb(45, 212, 191);
        static readonly Color Fg = Color.FromArgb(226, 232, 240);
        static readonly Color Mut = Color.FromArgb(148, 163, 184);

        public MainForm()
        {
            Text = "Hava Monitörü";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(560, 528);
            MinimumSize = new Size(480, 482);
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Bg; ForeColor = Fg;
            Font = new Font("Segoe UI", 10f);

            var title = new Label { Text = "Hava Kalitesi Monitörü", Font = new Font("Segoe UI Semibold", 16f), ForeColor = Fg, AutoSize = true, Location = new Point(20, 16) };
            var sub = new Label { Text = "Yerel ağdaki cihazı bulun ve paneli açın", ForeColor = Mut, AutoSize = true, Location = new Point(22, 50) };

            lst.Location = new Point(20, 84);
            lst.Size = new Size(520, 180);
            lst.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            lst.BackColor = Card; lst.ForeColor = Fg; lst.BorderStyle = BorderStyle.FixedSingle;
            lst.Font = new Font("Segoe UI", 10.5f);
            lst.DoubleClick += delegate { OpenSelected(); };

            bar.Location = new Point(20, 270); bar.Size = new Size(520, 6);
            bar.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            bar.Style = ProgressBarStyle.Continuous;

            lblStatus.Location = new Point(20, 282); lblStatus.Size = new Size(520, 22);
            lblStatus.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            lblStatus.ForeColor = Mut;

            Style(btnScan, "Ağı tara", false); btnScan.Location = new Point(20, 312);
            Style(btnOpen, "Paneli aç", true); btnOpen.Location = new Point(390, 312);
            btnScan.Anchor = AnchorStyles.Left | AnchorStyles.Bottom;
            btnOpen.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;

            var lblIp = new Label { Text = "Elle IP / adres:", ForeColor = Mut, AutoSize = true, Location = new Point(20, 368), Anchor = AnchorStyles.Left | AnchorStyles.Bottom };
            txtIp.Location = new Point(130, 364); txtIp.Size = new Size(250, 26);
            txtIp.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            txtIp.BackColor = Card; txtIp.ForeColor = Fg; txtIp.BorderStyle = BorderStyle.FixedSingle;
            Style(btnManual, "Bağlan", false); btnManual.Location = new Point(390, 360);
            btnManual.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;

            var lblCloud = new Label { Text = "İnternetten (bulut):", ForeColor = Mut, AutoSize = true, Location = new Point(20, 424), Anchor = AnchorStyles.Left | AnchorStyles.Bottom };
            txtCloud.Location = new Point(150, 420); txtCloud.Size = new Size(230, 26);
            txtCloud.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            txtCloud.BackColor = Card; txtCloud.ForeColor = Fg; txtCloud.BorderStyle = BorderStyle.FixedSingle;
            Style(btnCloud, "Bulut paneli", true); btnCloud.Location = new Point(390, 416);
            btnCloud.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;
            txtCloud.Text = ReadFile(CloudFile) ?? "";
            if (txtCloud.Text.Length == 0) txtCloud.Text = "https://<proje>.web.app";

            btnScan.Click += delegate { StartScan(); };
            btnOpen.Click += delegate { OpenSelected(); };
            btnManual.Click += delegate { ConnectManual(); };
            btnCloud.Click += delegate { OpenCloud(); };
            txtIp.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; ConnectManual(); } };
            txtCloud.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; OpenCloud(); } };

            Controls.AddRange(new Control[] { title, sub, lst, bar, lblStatus, btnScan, btnOpen, lblIp, txtIp, btnManual, lblCloud, txtCloud, btnCloud });

            // Sol üst: Geleceğin Mühendisleri GitHub bağlantısı
            foreach (Control c in Controls) c.Top += 52;
            Controls.Add(GithubKarti());

            // Tehlike durumu şeridi (GitHub kartının altında)
            // Pencere 50 px uzar: alta sabitli olanlar kendiliğinden iner,
            // üste sabitli olanları biz kaydırırız, liste ise aynı kalır.
            ClientSize = new Size(ClientSize.Width, ClientSize.Height + 50);
            MinimumSize = new Size(MinimumSize.Width, MinimumSize.Height + 50);
            foreach (Control c in Controls)
            {
                if (c.Top <= 56) continue;   // GitHub kartı
                bool ust = (c.Anchor & AnchorStyles.Top) != 0, alt = (c.Anchor & AnchorStyles.Bottom) != 0;
                if (ust && alt) { c.Top += 50; c.Height -= 50; }
                else if (!alt) c.Top += 50;
            }
            durumSerit.SetBounds(20, 60, 520, 42);
            durumSerit.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            durumSerit.Font = new Font("Segoe UI Semibold", 10.5f);
            durumSerit.TextAlign = ContentAlignment.MiddleLeft;
            durumSerit.Padding = new Padding(12, 0, 0, 0);
            durumSerit.BackColor = Card; durumSerit.ForeColor = Mut;
            durumSerit.Text = "Durum izleme: bir cihaz paneli açıldığında başlar";
            Controls.Add(durumSerit);

            tepsi.Icon = Icon ?? SystemIcons.Application;
            tepsi.Text = "Hava Monitörü";
            tepsi.Visible = true;
            tepsi.DoubleClick += delegate { Show(); WindowState = FormWindowState.Normal; Activate(); };
            tepsi.BalloonTipClicked += delegate { Show(); WindowState = FormWindowState.Normal; Activate(); };
            Resize += delegate { if (WindowState == FormWindowState.Minimized && izlenen != null) Hide(); };
            FormClosed += delegate { tepsi.Visible = false; tepsi.Dispose(); };
            izlemeSaati.Interval = 4000;
            izlemeSaati.Tick += delegate { DurumKontrol(); };
            yanipSaati.Interval = 500;
            yanipSaati.Tick += delegate
            {
                yanik = !yanik;
                durumSerit.BackColor = yanik ? Color.FromArgb(127, 29, 29) : Color.FromArgb(185, 28, 28);
            };

            Shown += delegate { AutoStart(); };
        }

        // ------------------------------------------------------------ tehlike uyarısı
        static readonly string[] BASLIK = { "Hava temiz", "DİKKAT: Hava kirleniyor", "TEHLİKE: Gaz algılandı!" };
        static readonly string[] METIN = {
            "Ortam güvenli.",
            "Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
            "Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187"
        };
        readonly Label durumSerit = new Label();
        readonly NotifyIcon tepsi = new NotifyIcon();
        readonly System.Windows.Forms.Timer izlemeSaati = new System.Windows.Forms.Timer();
        readonly System.Windows.Forms.Timer yanipSaati = new System.Windows.Forms.Timer();
        bool yanik;
        string izlenen;           // izlenen cihazın adresi
        int sonSeviye = -1;
        bool kontrolSuruyor;
        TehlikeForm uyariPenceresi;

        static int Seviye(string durum)
        {
            string d = (durum ?? "").ToUpperInvariant();
            if (d == "ALARM") return 2;
            if (d == "UYARI" || d == "WARN") return 1;
            return 0;
        }

        void IzlemeyiBaslat(string host)
        {
            izlenen = host; sonSeviye = -1;
            durumSerit.Text = "Durum izleniyor: " + host + " …";
            izlemeSaati.Start();
            DurumKontrol();
        }

        void DurumKontrol()
        {
            if (izlenen == null || kontrolSuruyor) return;
            kontrolSuruyor = true;
            string host = izlenen;
            Task.Factory.StartNew(() => Probe.Try(host, 3000)).ContinueWith(t =>
            {
                kontrolSuruyor = false;
                if (host != izlenen) return;
                var d = t.Result;
                if (d == null)
                {
                    durumSerit.Text = "⚠ Cihaza ulaşılamıyor: " + host;
                    durumSerit.BackColor = Card; durumSerit.ForeColor = Mut;
                    yanipSaati.Stop();
                    return;
                }
                int sev = Seviye(d.Status);
                string ad = d.Name ?? host;
                SeritGuncelle(sev, ad);
                if (sonSeviye == -1 ? sev > 0 : sev != sonSeviye) Uyar(sev, ad, sonSeviye);
                sonSeviye = sev;
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        void SeritGuncelle(int sev, string ad)
        {
            durumSerit.Text = (sev >= 2 ? "🚨  " : sev == 1 ? "⚠  " : "●  ") + ad + ": " + BASLIK[sev];
            durumSerit.ForeColor = sev == 0 ? Color.FromArgb(34, 197, 94) : Color.White;
            if (sev >= 2) { if (!yanipSaati.Enabled) yanipSaati.Start(); }
            else { yanipSaati.Stop(); durumSerit.BackColor = sev == 1 ? Color.FromArgb(180, 83, 9) : Card; }
            tepsi.Text = ("Hava Monitörü – " + ad + ": " + BASLIK[sev]);
            if (tepsi.Text.Length > 63) tepsi.Text = tepsi.Text.Substring(0, 63);
            Text = sev > 0 ? (sev >= 2 ? "🚨 TEHLİKE – " : "⚠ DİKKAT – ") + ad + " · Hava Monitörü" : "Hava Monitörü";
        }

        void Uyar(int sev, string ad, int onceki)
        {
            if (sev == 0)
            {
                if (onceki > 0) tepsi.ShowBalloonTip(6000, "Tehlike geçti · " + ad, "Hava tekrar temiz.", ToolTipIcon.Info);
                if (uyariPenceresi != null && !uyariPenceresi.IsDisposed) uyariPenceresi.Close();
                return;
            }
            tepsi.ShowBalloonTip(10000, BASLIK[sev] + " – " + ad, METIN[sev], sev >= 2 ? ToolTipIcon.Error : ToolTipIcon.Warning);
            Pencere.Yakip_Sondur(this);
            if (uyariPenceresi != null && !uyariPenceresi.IsDisposed) uyariPenceresi.Close();
            uyariPenceresi = new TehlikeForm(sev, ad, BASLIK[sev], METIN[sev]);
            uyariPenceresi.Show();
        }

        const string GITHUB_URL = "https://github.com/kivo-sudo/HAVA-internet-control-system";

        Control GithubKarti()
        {
            var kart = new Panel { Location = new Point(20, 12), Size = new Size(372, 40), BackColor = Card, Cursor = Cursors.Hand };
            kart.Paint += (s, e) =>
            {
                using (var p = new Pen(Color.FromArgb(38, 44, 54)))
                    e.Graphics.DrawRectangle(p, 0, 0, kart.Width - 1, kart.Height - 1);
            };
            var ikon = new PictureBox { Location = new Point(10, 8), Size = new Size(24, 24), SizeMode = PictureBoxSizeMode.Zoom, Cursor = Cursors.Hand };
            try
            {
                var st = typeof(MainForm).Assembly.GetManifestResourceStream("github.png");
                if (st != null) ikon.Image = Image.FromStream(st);
            }
            catch { }
            var yazi = new Label
            {
                Text = "Geleceğin Mühendisleri'nin GitHub adresini\nziyaret edebilirsiniz",
                Location = new Point(42, 3), Size = new Size(326, 34), ForeColor = Fg,
                Font = new Font("Segoe UI", 8.75f), TextAlign = ContentAlignment.MiddleLeft, Cursor = Cursors.Hand
            };
            EventHandler ac = delegate
            {
                try { Process.Start(new ProcessStartInfo(GITHUB_URL) { UseShellExecute = true }); }
                catch (Exception ex) { SetStatus("GitHub açılamadı: " + ex.Message); }
            };
            kart.Click += ac; ikon.Click += ac; yazi.Click += ac;
            EventHandler isikla = delegate { kart.BackColor = Color.FromArgb(26, 30, 38); };
            EventHandler sondur = delegate { if (!kart.ClientRectangle.Contains(kart.PointToClient(Cursor.Position))) kart.BackColor = Card; };
            foreach (Control c in new Control[] { kart, ikon, yazi }) { c.MouseEnter += isikla; c.MouseLeave += sondur; }
            kart.Controls.Add(ikon); kart.Controls.Add(yazi);
            new ToolTip().SetToolTip(yazi, GITHUB_URL);
            return kart;
        }

        void Style(Button b, string text, bool primary)
        {
            b.Text = text; b.Size = new Size(150, 38);
            b.FlatStyle = FlatStyle.Flat;
            b.FlatAppearance.BorderColor = Accent;
            b.BackColor = primary ? Accent : Card;
            b.ForeColor = primary ? Bg : Fg;
            b.Font = new Font("Segoe UI Semibold", 10f);
            b.Cursor = Cursors.Hand;
        }

        void SetStatus(string s) { if (InvokeRequired) BeginInvoke(new Action(() => lblStatus.Text = s)); else lblStatus.Text = s; }

        void AddDevice(Device d)
        {
            Action a = () =>
            {
                foreach (Device x in lst.Items) if (x.Host == d.Host) return;
                lst.Items.Add(d);
                if (lst.SelectedIndex < 0) lst.SelectedIndex = 0;
            };
            if (InvokeRequired) BeginInvoke(a); else a();
        }

        string LoadLast()
        {
            try { return File.Exists(CfgFile) ? File.ReadAllText(CfgFile).Trim() : null; } catch { return null; }
        }

        void SaveLast(string host)
        {
            try { Directory.CreateDirectory(cfgDir); File.WriteAllText(CfgFile, host); } catch { }
        }

        void AutoStart()
        {
            string last = LoadLast();
            if (!string.IsNullOrEmpty(last))
            {
                txtIp.Text = last;
                SetStatus("Son cihaz deneniyor: " + last + " ...");
                Task.Factory.StartNew(() =>
                {
                    var d = Probe.Try(last, 2500);
                    BeginInvoke(new Action(() =>
                    {
                        if (d != null) { AddDevice(d); SetStatus("Bağlanıldı: " + d.Host); OpenPanel(d.Host); }
                        else StartScan();
                    }));
                });
            }
            else StartScan();
        }

        void StartScan()
        {
            if (scanning) return;
            scanning = true;
            btnScan.Enabled = false;
            SetStatus("Ağ taranıyor...");
            var subnets = Probe.LocalSubnets();
            var hosts = new List<string> { "192.168.4.1", "hava-n2111-01.local", "gasmon.local" };
            string last = LoadLast();
            if (!string.IsNullOrEmpty(last) && !hosts.Contains(last)) hosts.Insert(0, last);
            foreach (var p in subnets) for (int i = 1; i < 255; i++) { string h = p + i; if (!hosts.Contains(h)) hosts.Add(h); }
            bar.Maximum = hosts.Count; bar.Value = 0;

            Task.Factory.StartNew(() =>
            {
                int done = 0, found = 0;
                var opts = new ParallelOptions { MaxDegreeOfParallelism = 64 };
                Parallel.ForEach(hosts, opts, h =>
                {
                    var d = Probe.Try(h, h.EndsWith(".local") ? 2500 : 900);
                    if (d != null) { Interlocked.Increment(ref found); AddDevice(d); }
                    int n = Interlocked.Increment(ref done);
                    if (n % 8 == 0 || n == hosts.Count)
                        BeginInvoke(new Action(() => { bar.Value = Math.Min(n, bar.Maximum); }));
                });
                BeginInvoke(new Action(() =>
                {
                    scanning = false; btnScan.Enabled = true; bar.Value = bar.Maximum;
                    if (found == 0)
                        SetStatus(subnets.Count == 0 ? "Ağ bağlantısı bulunamadı." :
                            "Yerel ağda cihaz yok. Evden uzaktaysanız \"Bulut paneli\"ni kullanın.");
                    else SetStatus(found + " cihaz bulundu. Seçip \"Paneli aç\"a basın.");
                }));
            });
        }

        void ConnectManual()
        {
            string h = txtIp.Text.Trim();
            if (h.StartsWith("http://")) h = h.Substring(7);
            if (h.StartsWith("https://")) h = h.Substring(8);
            h = h.TrimEnd('/');
            if (h.Length == 0) return;
            SetStatus("Bağlanılıyor: " + h + " ...");
            btnManual.Enabled = false;
            Task.Factory.StartNew(() =>
            {
                var d = Probe.Try(h, 4000);
                BeginInvoke(new Action(() =>
                {
                    btnManual.Enabled = true;
                    if (d == null) { SetStatus("Bu adreste cihaz yanıt vermedi: " + h); return; }
                    AddDevice(d);
                    OpenPanel(d.Host);
                }));
            });
        }

        void OpenSelected()
        {
            var d = lst.SelectedItem as Device;
            if (d == null) { SetStatus("Önce listeden bir cihaz seçin."); return; }
            OpenPanel(d.Host);
        }

        static string FindEdge()
        {
            string[] c = {
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), @"Microsoft\Edge\Application\msedge.exe"),
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Microsoft\Edge\Application\msedge.exe"),
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Microsoft\Edge\Application\msedge.exe")
            };
            return c.FirstOrDefault(File.Exists);
        }

        void OpenPanel(string host)
        {
            SaveLast(host);
            txtIp.Text = host;
            OpenUrl("http://" + host + "/");
            IzlemeyiBaslat(host);
        }

        void OpenUrl(string url)
        {
            string edge = FindEdge();
            try
            {
                if (edge != null)
                {
                    string profile = Path.Combine(cfgDir, "edge-profil");
                    Directory.CreateDirectory(profile);
                    Process.Start(new ProcessStartInfo(edge,
                        "--app=\"" + url + "\" --user-data-dir=\"" + profile + "\" --window-size=1200,860 --no-first-run --no-default-browser-check")
                    { UseShellExecute = false });
                }
                else Process.Start(url);
                SetStatus("Panel açıldı: " + url);
            }
            catch (Exception ex) { SetStatus("Açılamadı: " + ex.Message); }
        }
    }

    /// Görev çubuğundaki pencere düğmesini yakıp söndürür (FlashWindowEx).
    static class Pencere
    {
        [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
        struct FLASHWINFO { public uint cbSize; public IntPtr hwnd; public uint dwFlags; public uint uCount; public uint dwTimeout; }
        [System.Runtime.InteropServices.DllImport("user32.dll")]
        static extern bool FlashWindowEx(ref FLASHWINFO pwfi);
        public static void Yakip_Sondur(Form f)
        {
            try
            {
                var fi = new FLASHWINFO { hwnd = f.Handle, dwFlags = 3 | 12, uCount = uint.MaxValue, dwTimeout = 0 };
                fi.cbSize = (uint)System.Runtime.InteropServices.Marshal.SizeOf(fi);
                FlashWindowEx(ref fi);
            }
            catch { }
        }
    }

    /// Ekranın üstünde açılan, gözden kaçmayan tehlike penceresi.
    class TehlikeForm : Form
    {
        readonly System.Windows.Forms.Timer sure = new System.Windows.Forms.Timer();
        readonly int sev;
        bool yanik;

        public TehlikeForm(int seviye, string ad, string baslik, string metin)
        {
            sev = seviye;
            Text = baslik + " – " + ad;
            FormBorderStyle = FormBorderStyle.FixedToolWindow;
            StartPosition = FormStartPosition.CenterScreen;
            TopMost = true; ShowInTaskbar = true;
            ClientSize = new Size(520, 250);
            BackColor = sev >= 2 ? Color.FromArgb(185, 28, 28) : Color.FromArgb(180, 83, 9);
            ForeColor = Color.White;
            Font = new Font("Segoe UI", 10.5f);

            var ikon = new Label { Text = sev >= 2 ? "🚨" : "⚠", Font = new Font("Segoe UI Emoji", 28f), AutoSize = false, Size = new Size(72, 64), TextAlign = ContentAlignment.MiddleCenter, Location = new Point(14, 14) };
            var b = new Label { Text = baslik, Font = new Font("Segoe UI", 18f, FontStyle.Bold), AutoSize = true, Location = new Point(96, 20) };
            var cihaz = new Label { Text = ad, Font = new Font("Segoe UI Semibold", 11f), AutoSize = true, Location = new Point(99, 58) };
            var m = new Label { Text = metin, Location = new Point(22, 98), Size = new Size(476, 80) };
            var tamam = new Button
            {
                Text = "Gördüm", FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = BackColor,
                Font = new Font("Segoe UI", 11f, FontStyle.Bold), Size = new Size(140, 42), Location = new Point(358, 192), Cursor = Cursors.Hand
            };
            tamam.FlatAppearance.BorderSize = 0;
            tamam.Click += delegate { Close(); };
            Controls.AddRange(new Control[] { ikon, b, cihaz, m, tamam });
            AcceptButton = tamam;

            sure.Interval = sev >= 2 ? 600 : 2000;
            int tik = 0;
            sure.Tick += delegate
            {
                tik++;
                if (sev >= 2)
                {
                    yanik = !yanik;
                    BackColor = yanik ? Color.FromArgb(127, 29, 29) : Color.FromArgb(185, 28, 28);
                    tamam.ForeColor = BackColor;
                    if (tik % 4 == 0) System.Media.SystemSounds.Hand.Play();   // ALARM: susturulana kadar ses
                }
            };
            Shown += delegate
            {
                (sev >= 2 ? System.Media.SystemSounds.Hand : System.Media.SystemSounds.Exclamation).Play();
                sure.Start(); Activate();
            };
            FormClosed += delegate { sure.Stop(); sure.Dispose(); };
        }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            ServicePointManager.DefaultConnectionLimit = 128;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
