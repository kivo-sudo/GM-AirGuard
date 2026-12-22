// GM AirGuard - Windows istemcisi
// ESP32 hava kalitesi cihazını yerel ağda bulur, iki aşamalı doğrulamayla eşleşir
// (kod cihazın ekranında görünür, burada girilir) ve cihazın web panelini uygulamanın
// kendi penceresinde açar (Microsoft WebView2; yoksa Edge --app penceresi).
// Ayarlar, kod girişi ve panel aynı pencerede sayfa olarak açılır. Tema: Sistem /
// Karanlık / Aydınlık. Açılışta yeni sürüm denetlenir (hava-monitor.web.app/surum.json).
// Dil (Türkçe / İngilizce) ilk açılışta seçilir, Ayarlar'dan değiştirilir.
// Derleme: build.ps1 (.NET Framework 4.x csc.exe, C# 5; ek indirme gerekmez)

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.IO;
using System.Linq;
using System.Media;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly: System.Reflection.AssemblyTitle("GM AirGuard")]
[assembly: System.Reflection.AssemblyProduct("GM AirGuard")]
[assembly: System.Reflection.AssemblyVersion("1.9.0.0")]
[assembly: System.Reflection.AssemblyFileVersion("1.9.0.0")]

namespace HavaMonitor
{
    // ================================================================ ayarlar ve dil
    static class Ayar
    {
        public static readonly string Klasor = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "HavaMonitor");

        public static string Oku(string ad)
        {
            try { string f = Path.Combine(Klasor, ad); return File.Exists(f) ? File.ReadAllText(f).Trim() : null; } catch { return null; }
        }

        public static void Yaz(string ad, string deger)
        {
            try { Directory.CreateDirectory(Klasor); File.WriteAllText(Path.Combine(Klasor, ad), deger); } catch { }
        }

        public static void Sil(string ad)
        {
            try { File.Delete(Path.Combine(Klasor, ad)); } catch { }
        }

        /// "tr" veya "en"; hiç seçilmediyse null (ilk açılışta dil penceresi gösterilir).
        public static string Dil
        {
            get { string d = Oku("dil.txt"); return d == "en" || d == "tr" ? d : null; }
            set { Yaz("dil.txt", value); }
        }

        public static bool SesAcik
        {
            get { return Oku("ses.txt") != "0"; }
            set { Yaz("ses.txt", value ? "1" : "0"); }
        }

        /// Pencere kapatılınca (X) uygulama saatin yanında izlemeyi sürdürsün mü
        public static bool ArkaPlan
        {
            get { return Oku("arkaplan.txt") != "0"; }
            set { Yaz("arkaplan.txt", value ? "1" : "0"); }
        }

        /// "auto" (Windows'un ayarına uyar), "dark" (karanlık) veya "light" (aydınlık)
        public static string TemaSecim
        {
            get { string t = Oku("tema.txt"); return t == "dark" || t == "light" ? t : "auto"; }
            set { Yaz("tema.txt", value); }
        }

        public static bool Aydinlik
        {
            get
            {
                string t = TemaSecim;
                if (t != "auto") return t == "light";
                try
                {
                    object v = Microsoft.Win32.Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "AppsUseLightTheme", 1);
                    return !(v is int) || (int)v != 0;
                }
                catch { return false; }
            }
        }
    }

    static class Dil
    {
        public static bool En { get { return Ayar.Dil == "en"; } }
        public static string T(string tr, string en) { return En ? en : tr; }
        public static string Kod { get { return En ? "en" : "tr"; } }
    }

    // ================================================================ görünüm: kapak görseliyle uyumlu
    static class Tema
    {
        public static Color Bg = Color.FromArgb(13, 13, 15);
        public static Color Kart = Color.FromArgb(23, 23, 26);
        public static Color Kart2 = Color.FromArgb(31, 31, 35);
        public static Color Cizgi = Color.FromArgb(44, 44, 50);
        public static Color Vurgu = Color.FromArgb(255, 90, 54);       // #FF5A36
        public static Color VurguKoyu = Color.FromArgb(226, 72, 40);
        public static Color Yazi = Color.FromArgb(245, 245, 246);
        public static Color Soluk = Color.FromArgb(154, 154, 163);
        public static Color Iyi = Color.FromArgb(34, 197, 94);
        public static Color Kotu = Color.FromArgb(239, 68, 68);

        /// Karanlık veya aydınlık renkleri seçer; vurgu rengi (turuncu) ikisinde de aynı.
        public static void Uygula(bool aydinlik)
        {
            if (aydinlik)
            {
                Bg = Color.FromArgb(243, 244, 246); Kart = Color.White; Kart2 = Color.FromArgb(236, 238, 242);
                Cizgi = Color.FromArgb(214, 217, 224); Yazi = Color.FromArgb(16, 19, 24); Soluk = Color.FromArgb(86, 94, 109);
                Iyi = Color.FromArgb(22, 163, 74); Kotu = Color.FromArgb(220, 38, 38);
            }
            else
            {
                Bg = Color.FromArgb(13, 13, 15); Kart = Color.FromArgb(23, 23, 26); Kart2 = Color.FromArgb(31, 31, 35);
                Cizgi = Color.FromArgb(44, 44, 50); Yazi = Color.FromArgb(245, 245, 246); Soluk = Color.FromArgb(154, 154, 163);
                Iyi = Color.FromArgb(34, 197, 94); Kotu = Color.FromArgb(239, 68, 68);
            }
        }

        // Montserrat uygulamanın içine gömülü (font_*.ttf kaynakları, SIL OFL 1.1).
        // GDI+ (PrivateFontCollection) ve GDI (AddFontMemResourceEx) ikisine de yüklenir,
        // böylece WinForms etiketleri de bu yazı tipiyle çizilir. Yüklenemezse Segoe UI.
        static readonly PrivateFontCollection pfc = new PrivateFontCollection();
        static readonly List<IntPtr> bellek = new List<IntPtr>();
        static bool yuklendi;

        [DllImport("gdi32.dll")]
        static extern IntPtr AddFontMemResourceEx(IntPtr pbFont, uint cbFont, IntPtr pdv, ref uint pcFonts);

        static void Yukle()
        {
            if (yuklendi) return;
            yuklendi = true;
            foreach (string ad in new[] { "font_regular.ttf", "font_semibold.ttf", "font_bold.ttf" })
            {
                try
                {
                    var st = typeof(Tema).Assembly.GetManifestResourceStream(ad);
                    if (st == null) continue;
                    byte[] b = new byte[st.Length];
                    st.Read(b, 0, b.Length);
                    IntPtr p = Marshal.AllocCoTaskMem(b.Length);
                    Marshal.Copy(b, 0, p, b.Length);
                    bellek.Add(p);   // süreç boyunca serbest bırakılmaz
                    pfc.AddMemoryFont(p, b.Length);
                    uint n = 0;
                    AddFontMemResourceEx(p, (uint)b.Length, IntPtr.Zero, ref n);
                }
                catch { }
            }
        }

        static FontFamily Aile(string ad)
        {
            Yukle();
            foreach (var f in pfc.Families) if (f.Name == ad) return f;
            return null;
        }

        /// agirlik: 0 = normal, 1 = yarı kalın, 2 = kalın
        public static Font Yazi_(float boy, int agirlik)
        {
            try
            {
                if (agirlik == 1)
                {
                    var sb = Aile("Montserrat SemiBold");
                    if (sb != null) return new Font(sb, boy, FontStyle.Regular);
                }
                var m = Aile("Montserrat");
                if (m != null) return new Font(m, boy, agirlik >= 1 ? FontStyle.Bold : FontStyle.Regular);
            }
            catch { }
            return new Font(agirlik >= 1 ? "Segoe UI Semibold" : "Segoe UI", boy, agirlik == 2 ? FontStyle.Bold : FontStyle.Regular);
        }

        public static void Dugme(Button b, string text, bool birincil)
        {
            b.Text = text;
            b.FlatStyle = FlatStyle.Flat;
            b.FlatAppearance.BorderColor = birincil ? Vurgu : Cizgi;
            b.FlatAppearance.MouseOverBackColor = birincil ? VurguKoyu : Kart2;
            b.BackColor = birincil ? Vurgu : Kart;
            b.ForeColor = birincil ? Color.White : Yazi;
            b.Font = Yazi_(9.75f, 1);
            b.Cursor = Cursors.Hand;
        }
    }

    // ================================================================ buton sesleri (Epidemic Sound)
    // ses_<ad>.wav kaynakları, depo kökündeki sesler\ klasöründen build.ps1 ile gömülür.
    // Bir dosya yoksa o ses çalınmaz.
    static class Ses
    {
        static readonly Dictionary<string, SoundPlayer> oynaticilar = new Dictionary<string, SoundPlayer>();

        static SoundPlayer Al(string ad)
        {
            SoundPlayer p;
            if (oynaticilar.TryGetValue(ad, out p)) return p;
            p = null;
            try
            {
                var st = typeof(Ses).Assembly.GetManifestResourceStream("ses_" + ad + ".wav");
                if (st != null) { p = new SoundPlayer(st); p.Load(); }
            }
            catch { p = null; }
            oynaticilar[ad] = p;
            return p;
        }

        public static void Cal(string ad)
        {
            if (!Ayar.SesAcik) return;
            try { var p = Al(ad) ?? Al("tik"); if (p != null) p.Play(); } catch { }
        }

        /// Formdaki bütün düğmelere dokunma sesi bağlar.
        public static void Bagla(Control kok)
        {
            foreach (Control c in kok.Controls)
            {
                var b = c as Button;
                if (b != null && b.Tag as string != "sessiz") b.Click += delegate { Cal("tik"); };
                if (c.HasChildren) Bagla(c);
            }
        }
    }

    // ================================================================ cihaz ile konuşma
    class Device
    {
        public string Host;   // IP veya .local adı
        public string Name;
        public string Fw;
        public string Status;
        public override string ToString()
        {
            string s = Name ?? Dil.T("Cihaz", "Device");
            s += "  —  " + Host;
            if (!string.IsNullOrEmpty(Fw)) s += "  (v" + Fw + ")";
            if (!string.IsNullOrEmpty(Status)) s += "  [" + Status + "]";
            return s;
        }
    }

    static class Json
    {
        public static string Str(string json, string key)
        {
            // "anahtar":"değer" (iki nokta çevresinde boşluk olabilir)
            var m = Regex.Match(json ?? "", "\"" + Regex.Escape(key) + "\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"");
            return m.Success ? Regex.Unescape(m.Groups[1].Value) : null;
        }

        /// Sayı / true / false gibi tırnaksız değerler
        public static string Ham(string json, string key)
        {
            var m = Regex.Match(json ?? "", "\"" + Regex.Escape(key) + "\"\\s*:\\s*([^,}\\s\"]+)");
            return m.Success ? m.Groups[1].Value : null;
        }
    }

    static class Probe
    {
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
                        Name = Json.Str(j, "name"),
                        Fw = Json.Str(j, "fw"),
                        Status = Json.Str(j, "durum") ?? Json.Str(j, "status")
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

    /// İki aşamalı doğrulama: cihazın verdiği anahtar burada saklanır (eslesme.txt, "adres=anahtar").
    static class Eslesme
    {
        static Dictionary<string, string> Hepsi()
        {
            var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            string s = Ayar.Oku("eslesme.txt");
            if (s == null) return d;
            foreach (var satir in s.Split('\n'))
            {
                int i = satir.IndexOf('=');
                if (i > 0) d[satir.Substring(0, i).Trim()] = satir.Substring(i + 1).Trim();
            }
            return d;
        }

        public static string Anahtar(string host)
        {
            string t;
            return Hepsi().TryGetValue(host, out t) && t.Length == 32 ? t : null;
        }

        public static void Kaydet(string host, string anahtar)
        {
            var d = Hepsi();
            d[host] = anahtar;
            Ayar.Yaz("eslesme.txt", string.Join("\n", d.Select(kv => kv.Key + "=" + kv.Value)));
        }

        public static void HepsiniUnut()
        {
            Ayar.Sil("eslesme.txt");
            // Edge uygulama penceresinin çerezleri de silinsin (profil klasörü)
            try { Directory.Delete(Path.Combine(Ayar.Klasor, "edge-profil"), true); } catch { }
        }

        /// Yanıt kodu ve gövdesi; bağlantı kurulamazsa kod -1.
        public static KeyValuePair<int, string> Istek(string host, string yol, string govde)
        {
            try
            {
                var req = (HttpWebRequest)WebRequest.Create("http://" + host + yol);
                req.Timeout = 5000; req.ReadWriteTimeout = 6000; req.Proxy = null; req.KeepAlive = false;
                string a = Anahtar(host);
                if (a != null) req.Headers["X-GM-Auth"] = a;
                if (govde != null)
                {
                    req.Method = "POST";
                    req.ContentType = "application/x-www-form-urlencoded";
                    byte[] b = Encoding.UTF8.GetBytes(govde);
                    req.ContentLength = b.Length;
                    using (var s = req.GetRequestStream()) s.Write(b, 0, b.Length);
                }
                using (var resp = (HttpWebResponse)req.GetResponse())
                using (var sr = new StreamReader(resp.GetResponseStream()))
                    return new KeyValuePair<int, string>((int)resp.StatusCode, sr.ReadToEnd());
            }
            catch (WebException ex)
            {
                var r = ex.Response as HttpWebResponse;
                if (r == null) return new KeyValuePair<int, string>(-1, "");
                string g = "";
                try { using (var sr = new StreamReader(r.GetResponseStream())) g = sr.ReadToEnd(); } catch { }
                return new KeyValuePair<int, string>((int)r.StatusCode, g);
            }
            catch { return new KeyValuePair<int, string>(-1, ""); }
        }

        /// "ok" = eşleşmiş ya da cihaz kod istemiyor, "need" = kod gerekli, "err" = cihaza ulaşılamadı
        public static string Durum(string host)
        {
            var r = Istek(host, "/api/pair/check", null);
            if (r.Key == 404) return "ok";      // eski firmware: doğrulama yok
            if (r.Key != 200) return "err";
            bool auth = Json.Ham(r.Value, "auth") == "true";
            bool gerekli = Json.Ham(r.Value, "required") != "false";
            return auth || !gerekli ? "ok" : "need";
        }
    }

    // ================================================================ ilk açılış: dil seçimi
    class DilForm : Form
    {
        public DilForm()
        {
            Text = "GM AirGuard";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(420, 330);
            FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; MinimizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Tema.Bg; ForeColor = Tema.Yazi;

            var logo = new PictureBox { Image = Logo(64), Size = new Size(64, 64), Location = new Point(178, 26) };
            var b = new Label { Text = "GM AirGuard", Font = Tema.Yazi_(17f, 2), AutoSize = false, TextAlign = ContentAlignment.MiddleCenter, Bounds = new Rectangle(0, 98, 420, 34) };
            var a = new Label { Text = "Dil seçin  ·  Choose your language", ForeColor = Tema.Soluk, Font = Tema.Yazi_(9.75f, 0), AutoSize = false, TextAlign = ContentAlignment.MiddleCenter, Bounds = new Rectangle(0, 134, 420, 24) };
            var tr = new Button(); Tema.Dugme(tr, "Türkçe", true); tr.Bounds = new Rectangle(60, 178, 300, 46); tr.Font = Tema.Yazi_(11f, 1);
            var en = new Button(); Tema.Dugme(en, "English", false); en.Bounds = new Rectangle(60, 232, 300, 46); en.Font = Tema.Yazi_(11f, 1);
            var not = new Label { Text = "Ayarlar'dan değiştirilebilir  ·  You can change it in Settings", ForeColor = Tema.Soluk, Font = Tema.Yazi_(8.25f, 0), AutoSize = false, TextAlign = ContentAlignment.MiddleCenter, Bounds = new Rectangle(0, 292, 420, 22) };
            tr.Click += delegate { Ayar.Dil = "tr"; Ses.Cal("onay"); DialogResult = DialogResult.OK; };
            en.Click += delegate { Ayar.Dil = "en"; Ses.Cal("onay"); DialogResult = DialogResult.OK; };
            Controls.AddRange(new Control[] { logo, b, a, tr, en, not });
        }

        /// Kapak görselindeki rüzgâr simgesi: turuncu zemin, beyaz yuvarlak çizgiler
        public static Image Logo(int s)
        {
            var bmp = new Bitmap(s, s);
            using (var g = Graphics.FromImage(bmp))
            {
                g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                g.Clear(Color.Transparent);
                float r = s * 0.22f;
                using (var p = new System.Drawing.Drawing2D.GraphicsPath())
                {
                    p.AddArc(0, 0, r * 2, r * 2, 180, 90); p.AddArc(s - 1 - r * 2, 0, r * 2, r * 2, 270, 90);
                    p.AddArc(s - 1 - r * 2, s - 1 - r * 2, r * 2, r * 2, 0, 90); p.AddArc(0, s - 1 - r * 2, r * 2, r * 2, 90, 90);
                    p.CloseFigure();
                    using (var br = new SolidBrush(Tema.Vurgu)) g.FillPath(br, p);
                }
                float u = s / 24f;
                using (var pen = new Pen(Color.White, 2.2f * u) { StartCap = System.Drawing.Drawing2D.LineCap.Round, EndCap = System.Drawing.Drawing2D.LineCap.Round })
                {
                    g.DrawLine(pen, 5 * u, 9.5f * u, 14 * u, 9.5f * u);
                    g.DrawArc(pen, 12 * u, 5.5f * u, 4 * u, 4 * u, 90, -270);
                    g.DrawLine(pen, 5 * u, 13 * u, 16.5f * u, 13 * u);
                    g.DrawArc(pen, 14.5f * u, 13 * u, 4 * u, 4 * u, -90, 270);
                    g.DrawLine(pen, 5 * u, 16.5f * u, 9.5f * u, 16.5f * u);
                }
            }
            return bmp;
        }
    }

    // ================================================================ iki aşamalı doğrulama: kod girişi
    class KodForm : Form
    {
        /// Sayfa olarak gömülüyken kod doğrulanınca çağrılır
        public Action Tamam;
        readonly string host;
        readonly TextBox kod = new TextBox();
        readonly Label mesaj = new Label();
        readonly Button dogrula = new Button();
        readonly Button yeni = new Button();

        public KodForm(string host, string cihazAdi)
        {
            this.host = host;
            Text = Dil.T("Cihaz eşleştirme", "Device pairing") + " · GM AirGuard";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(440, 424);
            FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; MinimizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            BackColor = Tema.Bg; ForeColor = Tema.Yazi;

            var serit = new Panel { Bounds = new Rectangle(0, 0, 440, 5), BackColor = Tema.Vurgu };
            var logo = new PictureBox { Image = DilForm.Logo(52), Size = new Size(52, 52), Location = new Point(194, 24) };
            var cap = new Label { Text = Dil.T("İKİ AŞAMALI DOĞRULAMA", "TWO-STEP VERIFICATION"), ForeColor = Tema.Vurgu, Font = Tema.Yazi_(8.25f, 2), AutoSize = false, TextAlign = ContentAlignment.MiddleCenter, Bounds = new Rectangle(0, 84, 440, 20) };
            var b = new Label { Text = Dil.T("Cihaz kodunu girin", "Enter the device code"), Font = Tema.Yazi_(15f, 2), AutoSize = false, TextAlign = ContentAlignment.MiddleCenter, Bounds = new Rectangle(0, 104, 440, 32) };
            var a = new Label
            {
                Text = Dil.T("Cihazın ekranında 6 haneli bir kod belirdi. Kod 2 dakika geçerlidir.",
                             "A 6-digit code has appeared on the device screen. It is valid for 2 minutes.")
                       + "\n" + (cihazAdi ?? host) + "  ·  " + host,
                ForeColor = Tema.Soluk, Font = Tema.Yazi_(9f, 0), AutoSize = false, TextAlign = ContentAlignment.TopCenter, Bounds = new Rectangle(30, 140, 380, 60)
            };
            kod.Bounds = new Rectangle(90, 210, 260, 50);
            kod.Font = Tema.Yazi_(24f, 2);
            kod.MaxLength = 6; kod.TextAlign = HorizontalAlignment.Center;
            kod.BackColor = Tema.Kart; kod.ForeColor = Tema.Yazi; kod.BorderStyle = BorderStyle.FixedSingle;
            kod.KeyPress += (s, e) => { if (!char.IsDigit(e.KeyChar) && !char.IsControl(e.KeyChar)) e.Handled = true; };
            kod.TextChanged += delegate { if (kod.Text.Length == 6) Dogrula(); };

            Tema.Dugme(dogrula, Dil.T("Doğrula", "Verify"), true); dogrula.Bounds = new Rectangle(90, 274, 260, 42); dogrula.Tag = "sessiz";
            Tema.Dugme(yeni, Dil.T("Yeni kod iste", "Request a new code"), false); yeni.Bounds = new Rectangle(90, 322, 260, 36);
            mesaj.Bounds = new Rectangle(20, 366, 400, 48); mesaj.TextAlign = ContentAlignment.MiddleCenter; mesaj.ForeColor = Tema.Soluk; mesaj.Font = Tema.Yazi_(9f, 0);
            var iptal = new Button { DialogResult = DialogResult.Cancel, Bounds = new Rectangle(-100, -100, 10, 10) };   // Esc ile kapat
            dogrula.Click += delegate { Ses.Cal("onay"); Dogrula(); };
            yeni.Click += delegate { KodIste(); };
            Controls.AddRange(new Control[] { serit, logo, cap, b, a, kod, dogrula, yeni, mesaj, iptal });
            CancelButton = iptal;
            Ses.Bagla(this);
            Shown += delegate { KodIste(); kod.Focus(); };
        }

        void Mesaj(string s, Color c) { mesaj.Text = s; mesaj.ForeColor = c; }

        void KodIste()
        {
            Mesaj(Dil.T("Kod isteniyor…", "Requesting a code…"), Tema.Soluk);
            Task.Factory.StartNew(() => Eslesme.Istek(host, "/api/pair/start", "")).ContinueWith(t =>
            {
                if (IsDisposed) return;
                var r = t.Result;
                if (r.Key == 200) Mesaj(Dil.T("Kod cihaz ekranında gösteriliyor.", "The code is shown on the device screen."), Tema.Soluk);
                else if (r.Key == 429) { Ses.Cal("hata"); Mesaj(Kilit(r.Value), Tema.Kotu); }
                else { Ses.Cal("hata"); Mesaj(Dil.T("Cihaza ulaşılamadı.", "Could not reach the device."), Tema.Kotu); }
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        static string Kilit(string json)
        {
            return Dil.T("Çok fazla yanlış deneme. ", "Too many wrong attempts. Try again in ") + (Json.Ham(json, "wait") ?? "60")
                 + Dil.T(" sn sonra yeniden deneyin.", " s.");
        }

        void Dogrula()
        {
            string k = kod.Text.Trim();
            if (k.Length != 6) { Ses.Cal("hata"); Mesaj(Dil.T("Kod 6 haneli olmalı.", "The code must be 6 digits."), Tema.Kotu); return; }
            if (!dogrula.Enabled) return;
            dogrula.Enabled = false;
            Mesaj(Dil.T("Doğrulanıyor…", "Verifying…"), Tema.Soluk);
            Task.Factory.StartNew(() => Eslesme.Istek(host, "/api/pair/verify", "kod=" + k)).ContinueWith(t =>
            {
                if (IsDisposed) return;
                dogrula.Enabled = true;
                var r = t.Result;
                if (r.Key < 0) { Ses.Cal("hata"); Mesaj(Dil.T("Cihaza ulaşılamadı.", "Could not reach the device."), Tema.Kotu); return; }
                if (Json.Ham(r.Value, "ok") == "true")
                {
                    string anahtar = Json.Str(r.Value, "token");
                    if (anahtar != null && anahtar.Length == 32) Eslesme.Kaydet(host, anahtar);
                    Ses.Cal("basari");
                    Mesaj(Dil.T("Eşleşti! Panel açılıyor…", "Paired! Opening the dashboard…"), Tema.Iyi);
                    var s = new System.Windows.Forms.Timer { Interval = 700 };
                    s.Tick += delegate { s.Stop(); if (Modal) DialogResult = DialogResult.OK; else if (Tamam != null) Tamam(); };
                    s.Start();
                    return;
                }
                Ses.Cal("hata");
                kod.Text = "";
                string hata = Json.Str(r.Value, "err");
                if (hata == "wrong") Mesaj(Dil.T("Kod yanlış. Kalan deneme: ", "Wrong code. Attempts left: ") + Json.Ham(r.Value, "left"), Tema.Kotu);
                else if (hata == "locked") Mesaj(Kilit(r.Value), Tema.Kotu);
                else Mesaj(Dil.T("Kodun süresi doldu. Yeni kod isteyin.", "The code has expired. Request a new one."), Tema.Kotu);
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }
    }

    // ================================================================ ayarlar
    class AyarForm : Form
    {
        public bool DilDegisti, TemaDegisti;
        /// Sayfa olarak gömülüyken dil veya tema değişince çağrılır
        public Action Bitti;
        void Kapat() { if (Modal) Close(); else if (Bitti != null) Bitti(); }

        public AyarForm()
        {
            Text = Dil.T("Ayarlar", "Settings") + " · GM AirGuard";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(420, 440);
            FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; MinimizeBox = false;
            StartPosition = FormStartPosition.CenterParent;
            BackColor = Tema.Bg; ForeColor = Tema.Yazi;

            var serit = new Panel { Bounds = new Rectangle(0, 0, 420, 5), BackColor = Tema.Vurgu };
            var b = new Label { Text = Dil.T("Ayarlar", "Settings"), Font = Tema.Yazi_(15f, 2), AutoSize = true, Location = new Point(22, 20) };

            var dilB = new Label { Text = Dil.T("DİL", "LANGUAGE"), ForeColor = Tema.Vurgu, Font = Tema.Yazi_(8.25f, 2), AutoSize = true, Location = new Point(24, 66) };
            var tr = new Button { Tag = "sessiz" }; Tema.Dugme(tr, "Türkçe", !Dil.En); tr.Bounds = new Rectangle(22, 88, 184, 40);
            var en = new Button { Tag = "sessiz" }; Tema.Dugme(en, "English", Dil.En); en.Bounds = new Rectangle(214, 88, 184, 40);
            var dilA = new Label { Text = Dil.T("Cihaz paneli de seçilen dilde açılır.", "The device dashboard also opens in the selected language."), ForeColor = Tema.Soluk, Font = Tema.Yazi_(8.25f, 0), AutoSize = true, Location = new Point(24, 132) };
            tr.Click += delegate { if (Dil.En) { Ayar.Dil = "tr"; DilDegisti = true; Ses.Cal("onay"); Kapat(); } };
            en.Click += delegate { if (!Dil.En) { Ayar.Dil = "en"; DilDegisti = true; Ses.Cal("onay"); Kapat(); } };

            var temaB = new Label { Text = Dil.T("TEMA", "THEME"), ForeColor = Tema.Vurgu, Font = Tema.Yazi_(8.25f, 2), AutoSize = true, Location = new Point(24, 160) };
            var temalar = new[] { new[] { "auto", Dil.T("Sistem", "System") }, new[] { "dark", Dil.T("Karanlık", "Dark") }, new[] { "light", Dil.T("Aydınlık", "Light") } };
            var temaDugmeleri = new List<Control>();
            for (int i = 0; i < temalar.Length; i++)
            {
                string kod = temalar[i][0];
                var tb = new Button { Tag = "sessiz" };
                Tema.Dugme(tb, temalar[i][1], Ayar.TemaSecim == kod);
                tb.Bounds = new Rectangle(22 + i * 127, 182, 122, 38);
                tb.Click += delegate { if (Ayar.TemaSecim != kod) { Ayar.TemaSecim = kod; TemaDegisti = true; Ses.Cal("onay"); Kapat(); } };
                temaDugmeleri.Add(tb);
            }
            var temaA = new Label { Text = Dil.T("Cihaz paneli de bu temayla açılır.", "The device dashboard also opens with this theme."), ForeColor = Tema.Soluk, Font = Tema.Yazi_(8.25f, 0), AutoSize = true, Location = new Point(24, 224) };

            var ses = new CheckBox
            {
                Text = Dil.T("Buton sesleri", "Button sounds"), Checked = Ayar.SesAcik, Font = Tema.Yazi_(9.75f, 1),
                AutoSize = true, Location = new Point(24, 252), ForeColor = Tema.Yazi, FlatStyle = FlatStyle.Flat
            };
            ses.CheckedChanged += delegate { Ayar.SesAcik = ses.Checked; Ses.Cal("tik"); };
            var arka = new CheckBox
            {
                Text = Dil.T("Pencere kapalıyken de izle ve uyar", "Keep monitoring when the window is closed"), Checked = Ayar.ArkaPlan, Font = Tema.Yazi_(9.75f, 1),
                AutoSize = true, Location = new Point(24, 282), ForeColor = Tema.Yazi, FlatStyle = FlatStyle.Flat
            };
            arka.CheckedChanged += delegate { Ayar.ArkaPlan = arka.Checked; Ses.Cal("tik"); };

            var guvB = new Label { Text = Dil.T("GÜVENLİK", "SECURITY"), ForeColor = Tema.Vurgu, Font = Tema.Yazi_(8.25f, 2), AutoSize = true, Location = new Point(24, 320) };
            var unut = new Button(); Tema.Dugme(unut, Dil.T("Eşleşmiş cihazları unut", "Forget paired devices"), false); unut.Bounds = new Rectangle(22, 342, 376, 38);
            var unutA = new Label { Text = Dil.T("Bir sonraki bağlantıda cihaz ekranındaki kod yeniden sorulur.", "The code on the device screen will be asked again on the next connection."), ForeColor = Tema.Soluk, Font = Tema.Yazi_(8.25f, 0), AutoSize = false, Bounds = new Rectangle(24, 384, 376, 34) };
            unut.Click += delegate { Eslesme.HepsiniUnut(); unutA.Text = Dil.T("Eşleşmeler silindi.", "Pairings removed."); unutA.ForeColor = Tema.Iyi; };

            var surum = new Label { Text = "GM AirGuard v" + Application.ProductVersion, ForeColor = Tema.Soluk, Font = Tema.Yazi_(7.5f, 0), AutoSize = true, Location = new Point(24, 418) };
            Controls.AddRange(new Control[] { serit, b, dilB, tr, en, dilA, temaB, temaA, ses, arka, guvB, unut, unutA, surum });
            Controls.AddRange(temaDugmeleri.ToArray());
            Ses.Bagla(this);
        }
    }

    // ================================================================ ana pencere
    class MainForm : Form
    {
        readonly ListBox lst = new ListBox();
        readonly TextBox txtIp = new TextBox();
        readonly Button btnScan = new Button();
        readonly Button btnOpen = new Button();
        readonly Button btnManual = new Button();
        readonly Button btnAyar = new Button();
        readonly Label lblStatus = new Label();
        readonly ProgressBar bar = new ProgressBar();
        string CfgFile { get { return Path.Combine(Ayar.Klasor, "son_cihaz.txt"); } }
        string CloudFile { get { return Path.Combine(Ayar.Klasor, "bulut_adresi.txt"); } }
        readonly TextBox txtCloud = new TextBox();
        readonly Button btnCloud = new Button();
        /// Ayarlardan dil değişince pencere yeni dille baştan kurulur
        public bool YenidenAc;

        string ReadFile(string f)
        {
            try { return File.Exists(f) ? File.ReadAllText(f).Trim() : null; } catch { return null; }
        }

        void OpenCloud()
        {
            string u = txtCloud.Text.Trim();
            if (u.Length == 0 || u.Contains("<")) { SetStatus(Dil.T("Bulut panel adresini yazın (CIHAZ_BILGILERI.txt içinde: https://...web.app).", "Type the cloud dashboard address (in CIHAZ_BILGILERI.txt: https://...web.app).")); return; }
            if (!u.StartsWith("http://") && !u.StartsWith("https://")) u = "https://" + u;
            try { Directory.CreateDirectory(Ayar.Klasor); File.WriteAllText(CloudFile, u); } catch { }
            txtCloud.Text = u;
            WebAc(u + (u.Contains("?") ? "&" : "?") + PanelParametre(), Dil.T("Bulut paneli", "Cloud dashboard"));
        }
        volatile bool scanning;

        static Color Bg { get { return Tema.Bg; } }
        static Color Card { get { return Tema.Kart; } }
        static Color Fg { get { return Tema.Yazi; } }
        static Color Mut { get { return Tema.Soluk; } }

        // Sayfalar: ana ekran (cihaz listesi), üst çubuk + sayfa alanı (panel, ayarlar, kod)
        readonly Panel ana = new Panel();
        readonly Panel ust = new Panel();
        readonly Panel sayfa = new Panel();
        readonly Label sayfaBaslik = new Label();
        readonly Label guncelSerit = new Label();
        Control acikSayfa;
        Size anaBoyut;
        string yeniSurum;
        readonly System.Windows.Forms.Timer guncelSaati = new System.Windows.Forms.Timer();

        public MainForm()
        {
            Text = "GM AirGuard";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(560, 528);
            MinimumSize = new Size(480, 482);
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Bg; ForeColor = Fg;
            Font = Tema.Yazi_(9.75f, 0);

            var logo = new PictureBox { Image = DilForm.Logo(36), Size = new Size(36, 36), Location = new Point(20, 14) };
            var title = new Label { Text = "GM AirGuard", Font = Tema.Yazi_(15f, 2), ForeColor = Fg, AutoSize = true, Location = new Point(62, 12) };
            var sub = new Label { Text = Dil.T("Yerel ağdaki cihazı bulun ve paneli açın", "Find the device on your local network and open its dashboard"), ForeColor = Mut, AutoSize = true, Location = new Point(64, 44) };
            sub.Font = Tema.Yazi_(9f, 0);
            logo.Top = 18;

            lst.Location = new Point(20, 84);
            lst.Size = new Size(520, 180);
            lst.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            lst.BackColor = Card; lst.ForeColor = Fg; lst.BorderStyle = BorderStyle.FixedSingle;
            lst.Font = Tema.Yazi_(10f, 0);
            lst.DoubleClick += delegate { Ses.Cal("tik"); OpenSelected(); };

            bar.Location = new Point(20, 270); bar.Size = new Size(520, 6);
            bar.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            bar.Style = ProgressBarStyle.Continuous;

            lblStatus.Location = new Point(20, 282); lblStatus.Size = new Size(520, 22);
            lblStatus.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            lblStatus.ForeColor = Mut;

            Style(btnScan, Dil.T("Ağı tara", "Scan network"), false); btnScan.Location = new Point(20, 312);
            Style(btnOpen, Dil.T("Paneli aç", "Open dashboard"), true); btnOpen.Location = new Point(390, 312);
            btnScan.Anchor = AnchorStyles.Left | AnchorStyles.Bottom;
            btnOpen.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;

            var lblIp = new Label { Text = Dil.T("Elle IP / adres:", "Manual IP / address:"), ForeColor = Mut, AutoSize = true, Location = new Point(20, 368), Anchor = AnchorStyles.Left | AnchorStyles.Bottom };
            txtIp.Location = new Point(176, 364); txtIp.Size = new Size(204, 26);
            txtIp.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            txtIp.BackColor = Card; txtIp.ForeColor = Fg; txtIp.BorderStyle = BorderStyle.FixedSingle;
            Style(btnManual, Dil.T("Bağlan", "Connect"), false); btnManual.Location = new Point(390, 360);
            btnManual.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;

            var lblCloud = new Label { Text = Dil.T("İnternetten (bulut):", "Internet (cloud):"), ForeColor = Mut, AutoSize = true, Location = new Point(20, 424), Anchor = AnchorStyles.Left | AnchorStyles.Bottom };
            txtCloud.Location = new Point(176, 420); txtCloud.Size = new Size(204, 26);
            txtCloud.Anchor = AnchorStyles.Left | AnchorStyles.Right | AnchorStyles.Bottom;
            txtCloud.BackColor = Card; txtCloud.ForeColor = Fg; txtCloud.BorderStyle = BorderStyle.FixedSingle;
            Style(btnCloud, Dil.T("Bulut paneli", "Cloud dashboard"), true); btnCloud.Location = new Point(390, 416);
            btnCloud.Anchor = AnchorStyles.Right | AnchorStyles.Bottom;
            txtCloud.Text = ReadFile(CloudFile) ?? "";
            if (txtCloud.Text.Length == 0) txtCloud.Text = "https://<proje>.web.app";

            btnScan.Click += delegate { StartScan(); };
            btnOpen.Click += delegate { OpenSelected(); };
            btnManual.Click += delegate { ConnectManual(); };
            btnCloud.Click += delegate { OpenCloud(); };
            txtIp.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; Ses.Cal("tik"); ConnectManual(); } };
            txtCloud.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; Ses.Cal("tik"); OpenCloud(); } };

            Controls.AddRange(new Control[] { logo, title, sub, lst, bar, lblStatus, btnScan, btnOpen, lblIp, txtIp, btnManual, lblCloud, txtCloud, btnCloud });

            // Sol üst: Geleceğin Mühendisleri GitHub bağlantısı, sağ üst: Ayarlar
            foreach (Control c in Controls) c.Top += 52;
            Controls.Add(GithubKarti());
            Tema.Dugme(btnAyar, "⚙  " + Dil.T("Ayarlar", "Settings"), false);
            btnAyar.SetBounds(402, 12, 138, 40);
            btnAyar.Anchor = AnchorStyles.Top | AnchorStyles.Right;
            btnAyar.Click += delegate { AyarlariAc(); };
            Controls.Add(btnAyar);

            // Tehlike durumu şeridi (GitHub kartının altında)
            // Pencere 50 px uzar: alta sabitli olanlar kendiliğinden iner,
            // üste sabitli olanları biz kaydırırız, liste ise aynı kalır.
            ClientSize = new Size(ClientSize.Width, ClientSize.Height + 50);
            MinimumSize = new Size(MinimumSize.Width, MinimumSize.Height + 50);
            foreach (Control c in Controls)
            {
                if (c.Top <= 56) continue;   // GitHub kartı ve Ayarlar
                bool ust = (c.Anchor & AnchorStyles.Top) != 0, alt = (c.Anchor & AnchorStyles.Bottom) != 0;
                if (ust && alt) { c.Top += 50; c.Height -= 50; }
                else if (!alt) c.Top += 50;
            }
            durumSerit.SetBounds(20, 60, 520, 42);
            durumSerit.Anchor = AnchorStyles.Top | AnchorStyles.Left | AnchorStyles.Right;
            durumSerit.Font = Tema.Yazi_(10f, 1);
            durumSerit.TextAlign = ContentAlignment.MiddleLeft;
            durumSerit.Padding = new Padding(12, 0, 0, 0);
            durumSerit.BackColor = Card; durumSerit.ForeColor = Mut;
            durumSerit.Text = Dil.T("Durum izleme: bir cihaz paneli açıldığında başlar", "Status monitoring starts when a device dashboard is opened");
            Controls.Add(durumSerit);
            SayfalariKur();
            Ses.Bagla(this);

            tepsi.Icon = Icon ?? SystemIcons.Application;
            tepsi.Text = "GM AirGuard";
            tepsi.Visible = true;
            tepsi.DoubleClick += delegate { OneGetir(); };
            var menu = new ContextMenuStrip();
            menu.Items.Add(Dil.T("GM AirGuard'ı aç", "Open GM AirGuard"), null, delegate { OneGetir(); });
            menu.Items.Add(Dil.T("Çıkış (uyarılar durur)", "Exit (alerts stop)"), null, delegate { cikis = true; Close(); });
            tepsi.ContextMenuStrip = menu;
            FormClosing += (s, e) =>
            {
                // Çarpıya basılınca izleme sürsün: pencere saatin yanına gizlenir
                if (e.CloseReason != CloseReason.UserClosing || cikis || YenidenAc || !Ayar.ArkaPlan) return;
                if (izlenen == null && !BulutAcik)
                {
                    string son = LoadLast();
                    if (string.IsNullOrEmpty(son)) return;   // izlenecek cihaz yok: normal kapan
                    IzlemeyiBaslat(son);
                }
                e.Cancel = true;
                Hide();
                balonGuncelleme = false;
                tepsi.ShowBalloonTip(5000, Dil.T("GM AirGuard izlemeye devam ediyor", "GM AirGuard keeps monitoring"),
                    Dil.T("Tehlike olursa uyarır. Tamamen kapatmak için saatin yanındaki simgeye sağ tıklayıp Çıkış'ı seçin.",
                          "It will alert you in case of danger. To quit, right-click the icon next to the clock and choose Exit."), ToolTipIcon.Info);
            };
            tepsi.BalloonTipClicked += delegate
            {
                if (balonGuncelleme) { balonGuncelleme = false; IndirmeSayfasi(); return; }
                OneGetir();
            };
            Resize += delegate { if (WindowState == FormWindowState.Minimized && izlenen != null) Hide(); };
            FormClosed += delegate
            {
                // Dil/tema değişince pencere yeniden kurulur: eskisi izlemeye devam edip çift uyarı vermesin
                izlenen = null;
                izlemeSaati.Stop(); yanipSaati.Stop(); guncelSaati.Stop();
                tepsi.Visible = false; tepsi.Dispose();
            };
            izlemeSaati.Interval = 4000;
            izlemeSaati.Tick += delegate { DurumKontrol(); };
            yanipSaati.Interval = 500;
            yanipSaati.Tick += delegate
            {
                yanik = !yanik;
                durumSerit.BackColor = yanik ? Color.FromArgb(127, 29, 29) : Color.FromArgb(185, 28, 28);
            };

            Shown += delegate { AutoStart(); GuncellemeDenetle(); };
            guncelSaati.Interval = 6 * 3600 * 1000;
            guncelSaati.Tick += delegate { GuncellemeDenetle(); };
            guncelSaati.Start();
        }

        bool balonGuncelleme;
        bool cikis;               // tepsi menüsünden "Çıkış" seçildi
        Control bulutSayfa;       // açık bulut paneli (uyarıları uygulamaya iletir)
        bool BulutAcik { get { return bulutSayfa != null && !bulutSayfa.IsDisposed; } }

        /// Gizli veya küçültülmüş pencereyi öne getirir.
        public void OneGetir()
        {
            Show();
            if (WindowState == FormWindowState.Minimized) WindowState = FormWindowState.Normal;
            Activate();
        }

        /// Bulut panelinin verdiği uyarı: cihaz yerelden izlenmiyorsa Windows uyarısı gösterilir.
        void BulutUyari(int sev, string baslik)
        {
            int k = baslik.LastIndexOf(" – ");
            string ad = k >= 0 ? baslik.Substring(k + 3) : baslik;
            if (izlenen != null && ad == izlenenAd && (DateTime.UtcNow - sonUlasma).TotalSeconds < 20) return;
            Uyar(Math.Max(0, Math.Min(2, sev)), ad, 1);
        }

        void SayfalariKur()
        {
            ana.SetBounds(0, 0, ClientSize.Width, ClientSize.Height);
            ana.BackColor = Bg;
            foreach (var c in Controls.Cast<Control>().ToArray()) { Controls.Remove(c); ana.Controls.Add(c); }
            ana.Dock = DockStyle.Fill;

            ust.Height = 54; ust.BackColor = Card; ust.Visible = false;
            ust.Paint += (s, e) => { using (var p = new Pen(Tema.Cizgi)) e.Graphics.DrawLine(p, 0, ust.Height - 1, ust.Width, ust.Height - 1); };
            var geri = new Button(); Tema.Dugme(geri, "‹  " + Dil.T("Geri", "Back"), false); geri.SetBounds(12, 9, 112, 36);
            geri.Click += delegate { SayfaKapat(true); };
            var logo = new PictureBox { Image = DilForm.Logo(26), Size = new Size(26, 26), Location = new Point(138, 14) };
            sayfaBaslik.SetBounds(172, 12, 600, 30); sayfaBaslik.Font = Tema.Yazi_(11.5f, 2); sayfaBaslik.ForeColor = Fg;
            sayfaBaslik.Anchor = AnchorStyles.Left | AnchorStyles.Top | AnchorStyles.Right;
            ust.Controls.AddRange(new Control[] { geri, logo, sayfaBaslik });

            sayfa.BackColor = Bg; sayfa.Visible = false;
            sayfa.Resize += delegate { Ortala(); };

            // Yeni sürüm şeridi (yalnızca güncelleme varsa görünür)
            guncelSerit.Height = 36; guncelSerit.Visible = false; guncelSerit.Cursor = Cursors.Hand;
            guncelSerit.BackColor = Tema.Vurgu; guncelSerit.ForeColor = Color.White;
            guncelSerit.Font = Tema.Yazi_(9.75f, 2); guncelSerit.TextAlign = ContentAlignment.MiddleCenter;
            guncelSerit.Click += delegate { Ses.Cal("tik"); IndirmeSayfasi(); };

            // Yerleşim sırası: son eklenen önce yerleşir (üstte güncelleme şeridi, sonra üst çubuk)
            Controls.Add(ana);
            Controls.Add(sayfa);
            Controls.Add(ust);
            Controls.Add(guncelSerit);
            sayfa.Dock = DockStyle.Fill; ust.Dock = DockStyle.Top; guncelSerit.Dock = DockStyle.Top;
        }

        /// Panel, ayarlar veya kod ekranını ana pencerenin içinde açar.
        void SayfaAc(Control c, string baslik, bool genis)
        {
            SayfaKapat(false);
            var f = c as Form;
            if (f != null)
            {
                f.TopLevel = false; f.FormBorderStyle = FormBorderStyle.None; f.Dock = DockStyle.None;
            }
            else c.Dock = DockStyle.Fill;
            sayfaBaslik.Text = baslik;
            sayfa.Controls.Add(c);
            acikSayfa = c;
            if (!sayfa.Visible) anaBoyut = ClientSize;
            ana.Visible = false; ust.Visible = true; sayfa.Visible = true;
            if (genis && WindowState == FormWindowState.Normal)
            {
                var alan = Screen.FromControl(this).WorkingArea;
                int w = Math.Min(1200, alan.Width - 40), h = Math.Min(860, alan.Height - 40);
                if (ClientSize.Width < w || ClientSize.Height < h)
                {
                    ClientSize = new Size(Math.Max(ClientSize.Width, w), Math.Max(ClientSize.Height, h));
                    Left = Math.Max(alan.Left, alan.Left + (alan.Width - Width) / 2);
                    Top = Math.Max(alan.Top, alan.Top + (alan.Height - Height) / 2);
                }
            }
            if (f != null) f.Show();
            Ortala();
        }

        void Ortala()
        {
            var f = acikSayfa as Form;
            if (f == null) return;
            f.Location = new Point(Math.Max(0, (sayfa.ClientSize.Width - f.Width) / 2), 24);
        }

        void SayfaKapat(bool anaEkrana)
        {
            if (acikSayfa != null)
            {
                var c = acikSayfa; acikSayfa = null;
                sayfa.Controls.Remove(c);
                c.Dispose();
            }
            if (!anaEkrana) return;
            sayfa.Visible = false; ust.Visible = false; ana.Visible = true;
            if (WindowState == FormWindowState.Normal && anaBoyut.Width > 0) ClientSize = anaBoyut;
            Text = "GM AirGuard";
        }

        /// Paneli uygulamanın içinde açar; WebView2 yoksa eskisi gibi ayrı pencerede.
        void WebAc(string url, string baslik)
        {
            string gorunen = Regex.Replace(url, "[?&]gmauth=[0-9a-f]+", "");
            if (Web.Var)
            {
                try
                {
                    bool bulut = url.StartsWith("https://");
                    var w = Web.Sayfa(url, Bg, bulut ? BulutUyari : (Action<int, string>)null);
                    SayfaAc(w, baslik, true);
                    bulutSayfa = bulut ? w : null;
                    SetStatus(Dil.T("Panel açıldı: ", "Dashboard opened: ") + gorunen);
                    return;
                }
                catch (Exception ex) { SetStatus(Dil.T("Uygulama içi görünüm açılamadı: ", "Could not open the in-app view: ") + ex.Message); }
            }
            OpenUrl(url);
        }

        string PanelParametre() { return "lang=" + Dil.Kod + "&theme=" + (Ayar.Aydinlik ? "light" : "dark"); }

        // ------------------------------------------------------------ yeni sürüm bildirimi
        void GuncellemeDenetle()
        {
            Task.Factory.StartNew(() => Guncelleme.Denetle()).ContinueWith(t =>
            {
                if (IsDisposed || t.Result == null || t.Result == yeniSurum) return;
                yeniSurum = t.Result;
                guncelSerit.Text = "⬇  " + Dil.T("Yeni sürüm var (v", "A new version is available (v") + yeniSurum + Dil.T("), indirmek için tıklayın", "). Click to download");
                guncelSerit.Visible = true;
                balonGuncelleme = true;
                tepsi.ShowBalloonTip(10000, Dil.T("Yeni sürüm var, indir", "New version available, download it"),
                    "GM AirGuard v" + yeniSurum + Dil.T(" indirilebilir. İndirmek için tıklayın.", " is available. Click to download."), ToolTipIcon.Info);
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        void IndirmeSayfasi()
        {
            try { Process.Start(new ProcessStartInfo(Guncelleme.Indir) { UseShellExecute = true }); }
            catch (Exception ex) { SetStatus(ex.Message); }
        }

        void AyarlariAc()
        {
            var f = new AyarForm();
            f.Bitti = delegate
            {
                // Dil veya tema değişti: pencere yeni ayarla baştan kurulur
                BeginInvoke(new Action(() => { YenidenAc = true; Close(); }));
            };
            SayfaAc(f, Dil.T("Ayarlar", "Settings"), false);
        }

        // ------------------------------------------------------------ tehlike uyarısı
        static string Baslik(int sev)
        {
            if (sev >= 2) return Dil.T("TEHLİKE: Gaz algılandı!", "DANGER: Gas detected!");
            if (sev == 1) return Dil.T("DİKKAT: Hava kirleniyor", "CAUTION: Air is getting polluted");
            return Dil.T("Hava temiz", "Air is clean");
        }
        static string Metin(int sev)
        {
            if (sev >= 2) return Dil.T("Ortamı hemen terk edin ve pencereleri açın. Elektrik düğmelerine dokunmayın, ateş yakmayın. Acil: 112 · Doğalgaz arıza: 187",
                                       "Leave the room now and open the windows. Do not touch light switches or light a flame. Emergency: 112 · Gas emergency: 187");
            if (sev == 1) return Dil.T("Gaz veya duman seviyesi yükseliyor. Ortamı havalandırın ve kaynağı kontrol edin.",
                                       "Gas or smoke level is rising. Ventilate the room and check the source.");
            return Dil.T("Ortam güvenli.", "The room is safe.");
        }
        readonly Label durumSerit = new Label();
        readonly NotifyIcon tepsi = new NotifyIcon();
        readonly System.Windows.Forms.Timer izlemeSaati = new System.Windows.Forms.Timer();
        readonly System.Windows.Forms.Timer yanipSaati = new System.Windows.Forms.Timer();
        bool yanik;
        string izlenen;           // izlenen cihazın adresi
        int sonSeviye = -1;
        string izlenenAd; DateTime sonUlasma = DateTime.MinValue;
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
            durumSerit.Text = Dil.T("Durum izleniyor: ", "Monitoring status: ") + host + " …";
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
                if (IsDisposed || host != izlenen) return;
                var d = t.Result;
                if (d == null)
                {
                    durumSerit.Text = "⚠ " + Dil.T("Cihaza ulaşılamıyor: ", "Cannot reach the device: ") + host;
                    durumSerit.BackColor = Card; durumSerit.ForeColor = Mut;
                    yanipSaati.Stop();
                    return;
                }
                int sev = Seviye(d.Status);
                string ad = d.Name ?? host;
                izlenenAd = ad; sonUlasma = DateTime.UtcNow;
                SeritGuncelle(sev, ad);
                if (sonSeviye == -1 ? sev > 0 : sev != sonSeviye) Uyar(sev, ad, sonSeviye);
                sonSeviye = sev;
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        void SeritGuncelle(int sev, string ad)
        {
            durumSerit.Text = (sev >= 2 ? "🚨  " : sev == 1 ? "⚠  " : "●  ") + ad + ": " + Baslik(sev);
            durumSerit.ForeColor = sev == 0 ? Tema.Iyi : Color.White;
            if (sev >= 2) { if (!yanipSaati.Enabled) yanipSaati.Start(); }
            else { yanipSaati.Stop(); durumSerit.BackColor = sev == 1 ? Color.FromArgb(180, 83, 9) : Card; }
            // Windows 63 karakterden uzun metinde hata verir (uyarı da gösterilmezdi): önce kısalt
            string ipucu = "GM AirGuard – " + ad + ": " + Baslik(sev);
            tepsi.Text = ipucu.Length > 63 ? ipucu.Substring(0, 63) : ipucu;
            Text = sev > 0 ? (sev >= 2 ? Dil.T("🚨 TEHLİKE – ", "🚨 DANGER – ") : Dil.T("⚠ DİKKAT – ", "⚠ CAUTION – ")) + ad + " · GM AirGuard" : "GM AirGuard";
        }

        void Uyar(int sev, string ad, int onceki)
        {
            balonGuncelleme = false;   // bu balona tıklanınca indirme sayfası değil uygulama açılsın
            if (sev == 0)
            {
                if (onceki > 0) tepsi.ShowBalloonTip(6000, Dil.T("Tehlike geçti · ", "Danger over · ") + ad, Dil.T("Hava tekrar temiz.", "The air is clean again."), ToolTipIcon.Info);
                if (uyariPenceresi != null && !uyariPenceresi.IsDisposed) uyariPenceresi.Close();
                return;
            }
            tepsi.ShowBalloonTip(10000, Baslik(sev) + " – " + ad, Metin(sev), sev >= 2 ? ToolTipIcon.Error : ToolTipIcon.Warning);
            Pencere.Yakip_Sondur(this);
            if (uyariPenceresi != null && !uyariPenceresi.IsDisposed) uyariPenceresi.Close();
            uyariPenceresi = new TehlikeForm(sev, ad, Baslik(sev), Metin(sev));
            uyariPenceresi.Show();
        }

        const string GITHUB_URL = "https://github.com/kivo-sudo/GM-AirGuard";

        Control GithubKarti()
        {
            var kart = new Panel { Location = new Point(20, 12), Size = new Size(372, 40), BackColor = Card, Cursor = Cursors.Hand };
            kart.Paint += (s, e) =>
            {
                using (var p = new Pen(Tema.Cizgi))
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
                Text = Dil.T("Geleceğin Mühendisleri'nin GitHub adresini\nziyaret edebilirsiniz", "Visit the Geleceğin Mühendisleri\nGitHub page"),
                Location = new Point(42, 3), Size = new Size(326, 34), ForeColor = Fg,
                Font = Tema.Yazi_(8.25f, 0), TextAlign = ContentAlignment.MiddleLeft, Cursor = Cursors.Hand
            };
            EventHandler ac = delegate
            {
                Ses.Cal("tik");
                try { Process.Start(new ProcessStartInfo(GITHUB_URL) { UseShellExecute = true }); }
                catch (Exception ex) { SetStatus(Dil.T("GitHub açılamadı: ", "Could not open GitHub: ") + ex.Message); }
            };
            kart.Click += ac; ikon.Click += ac; yazi.Click += ac;
            EventHandler isikla = delegate { kart.BackColor = Tema.Kart2; };
            EventHandler sondur = delegate { if (!kart.ClientRectangle.Contains(kart.PointToClient(Cursor.Position))) kart.BackColor = Card; };
            foreach (Control c in new Control[] { kart, ikon, yazi }) { c.MouseEnter += isikla; c.MouseLeave += sondur; }
            kart.Controls.Add(ikon); kart.Controls.Add(yazi);
            new ToolTip().SetToolTip(yazi, GITHUB_URL);
            return kart;
        }

        void Style(Button b, string text, bool primary)
        {
            Tema.Dugme(b, text, primary);
            b.Size = new Size(150, 38);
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
            try { Directory.CreateDirectory(Ayar.Klasor); File.WriteAllText(CfgFile, host); } catch { }
        }

        void AutoStart()
        {
            string last = LoadLast();
            if (!string.IsNullOrEmpty(last))
            {
                txtIp.Text = last;
                SetStatus(Dil.T("Son cihaz deneniyor: ", "Trying the last device: ") + last + " ...");
                Task.Factory.StartNew(() =>
                {
                    var d = Probe.Try(last, 2500);
                    BeginInvoke(new Action(() =>
                    {
                        if (d != null) { AddDevice(d); OpenPanel(d.Host, d.Name); }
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
            SetStatus(Dil.T("Ağ taranıyor...", "Scanning network..."));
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
                        SetStatus(subnets.Count == 0 ? Dil.T("Ağ bağlantısı bulunamadı.", "No network connection found.") :
                            Dil.T("Yerel ağda cihaz yok. Evden uzaktaysanız \"Bulut paneli\"ni kullanın.", "No device on the local network. When away from home, use \"Cloud dashboard\"."));
                    else SetStatus(found + Dil.T(" cihaz bulundu. Seçip \"Paneli aç\"a basın.", " device(s) found. Select one and press \"Open dashboard\"."));
                }));
            });
        }

        void ConnectManual()
        {
            string h = txtIp.Text.Trim();
            if (h.StartsWith("http://")) h = h.Substring(7);
            if (h.StartsWith("https://")) h = h.Substring(8);
            int egik = h.IndexOf('/');
            if (egik >= 0) h = h.Substring(0, egik);   // yapıştırılan adresin sonundaki sayfa yolunu at
            if (h.Length == 0) return;
            SetStatus(Dil.T("Bağlanılıyor: ", "Connecting: ") + h + " ...");
            btnManual.Enabled = false;
            Task.Factory.StartNew(() =>
            {
                var d = Probe.Try(h, 4000);
                BeginInvoke(new Action(() =>
                {
                    btnManual.Enabled = true;
                    if (d == null) { Ses.Cal("hata"); SetStatus(Dil.T("Bu adreste cihaz yanıt vermedi: ", "No device answered at this address: ") + h); return; }
                    AddDevice(d);
                    OpenPanel(d.Host, d.Name);
                }));
            });
        }

        void OpenSelected()
        {
            var d = lst.SelectedItem as Device;
            if (d == null) { SetStatus(Dil.T("Önce listeden bir cihaz seçin.", "Select a device from the list first.")); return; }
            OpenPanel(d.Host, d.Name);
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

        /// Önce eşleşme denetlenir: gerekirse cihaz ekranındaki kod burada sorulur.
        void OpenPanel(string host, string ad)
        {
            SaveLast(host);
            txtIp.Text = host;
            SetStatus(Dil.T("Eşleşme denetleniyor: ", "Checking pairing: ") + host + " ...");
            Task.Factory.StartNew(() => Eslesme.Durum(host)).ContinueWith(t =>
            {
                string durum = t.Result;
                if (durum == "err") { Ses.Cal("hata"); SetStatus(Dil.T("Cihaza ulaşılamadı: ", "Could not reach the device: ") + host); return; }
                if (durum == "need")
                {
                    var f = new KodForm(host, ad);
                    f.Tamam = delegate { BeginInvoke(new Action(() => PaneliYukle(host, ad))); };
                    SayfaAc(f, Dil.T("Cihaz eşleştirme", "Device pairing") + " · " + (ad ?? host), false);
                    return;
                }
                PaneliYukle(host, ad);
            }, TaskScheduler.FromCurrentSynchronizationContext());
        }

        void PaneliYukle(string host, string ad)
        {
            string url = "http://" + host + "/?" + PanelParametre();
            string anahtar = Eslesme.Anahtar(host);
            if (anahtar != null) url += "&gmauth=" + anahtar;
            WebAc(url, (ad ?? host) + "  ·  " + host);
            IzlemeyiBaslat(host);
        }

        void OpenUrl(string url)
        {
            string edge = FindEdge();
            try
            {
                if (edge != null)
                {
                    string profile = Path.Combine(Ayar.Klasor, "edge-profil");
                    Directory.CreateDirectory(profile);
                    Process.Start(new ProcessStartInfo(edge,
                        "--app=\"" + url + "\" --user-data-dir=\"" + profile + "\" --window-size=1200,860 --no-first-run --no-default-browser-check")
                    { UseShellExecute = false });
                }
                else Process.Start(url);
                // Anahtar durum satırında görünmesin
                SetStatus(Dil.T("Panel açıldı: ", "Dashboard opened: ") + Regex.Replace(url, "[?&]gmauth=[0-9a-f]+", ""));
            }
            catch (Exception ex) { SetStatus(Dil.T("Açılamadı: ", "Could not open: ") + ex.Message); }
        }
    }

    /// Görev çubuğundaki pencere düğmesini yakıp söndürür (FlashWindowEx).
    static class Pencere
    {
        [StructLayout(LayoutKind.Sequential)]
        struct FLASHWINFO { public uint cbSize; public IntPtr hwnd; public uint dwFlags; public uint uCount; public uint dwTimeout; }
        [DllImport("user32.dll")]
        static extern bool FlashWindowEx(ref FLASHWINFO pwfi);
        public static void Yakip_Sondur(Form f)
        {
            try
            {
                var fi = new FLASHWINFO { hwnd = f.Handle, dwFlags = 3 | 12, uCount = uint.MaxValue, dwTimeout = 0 };
                fi.cbSize = (uint)Marshal.SizeOf(fi);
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
            Font = Tema.Yazi_(10f, 0);

            var ikon = new Label { Text = sev >= 2 ? "🚨" : "⚠", Font = new Font("Segoe UI Emoji", 28f), AutoSize = false, Size = new Size(72, 64), TextAlign = ContentAlignment.MiddleCenter, Location = new Point(14, 14) };
            var b = new Label { Text = baslik, Font = Tema.Yazi_(16f, 2), AutoSize = true, Location = new Point(96, 22) };
            var cihaz = new Label { Text = ad, Font = Tema.Yazi_(10.5f, 1), AutoSize = true, Location = new Point(99, 58) };
            var m = new Label { Text = metin, Location = new Point(22, 98), Size = new Size(476, 80) };
            var tamam = new Button
            {
                Text = Dil.T("Gördüm", "Got it"), FlatStyle = FlatStyle.Flat, BackColor = Color.White, ForeColor = BackColor,
                Font = Tema.Yazi_(11f, 2), Size = new Size(140, 42), Location = new Point(358, 192), Cursor = Cursors.Hand
            };
            tamam.FlatAppearance.BorderSize = 0;
            tamam.Click += delegate { Ses.Cal("tik"); Close(); };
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
                    if (tik % 4 == 0) SystemSounds.Hand.Play();   // ALARM: susturulana kadar ses
                }
            };
            Shown += delegate
            {
                (sev >= 2 ? SystemSounds.Hand : SystemSounds.Exclamation).Play();
                sure.Start(); Activate();
            };
            FormClosed += delegate { sure.Stop(); sure.Dispose(); };
        }
    }

    // ================================================================ uygulama içi web görünümü (WebView2)
    // Microsoft.Web.WebView2 DLL'leri (lib\webview2, Microsoft lisansı) kurulum programı
    // tarafından HavaMonitor.exe'nin yanına konur. DLL'ler ya da bilgisayarda WebView2 Runtime
    // (Windows 10/11'de hazır gelir) yoksa panel eskisi gibi Edge penceresinde açılır.
    static class Web
    {
        static string klasor;
        public static bool Var;

        public static void Hazirla()
        {
            try
            {
                klasor = AppDomain.CurrentDomain.BaseDirectory;
                if (!File.Exists(Path.Combine(klasor, "Microsoft.Web.WebView2.Core.dll")) ||
                    !File.Exists(Path.Combine(klasor, "Microsoft.Web.WebView2.WinForms.dll")) ||
                    !File.Exists(Path.Combine(klasor, "WebView2Loader.dll"))) { Var = false; return; }
                AppDomain.CurrentDomain.AssemblyResolve += (s, e) =>
                {
                    string p = Path.Combine(klasor, new System.Reflection.AssemblyName(e.Name).Name + ".dll");
                    return File.Exists(p) ? System.Reflection.Assembly.LoadFrom(p) : null;
                };
                Var = Baslat();
            }
            catch { Var = false; }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        static bool Baslat()
        {
            Microsoft.Web.WebView2.Core.CoreWebView2Environment.SetLoaderDllFolderPath(klasor);
            return !string.IsNullOrEmpty(Microsoft.Web.WebView2.Core.CoreWebView2Environment.GetAvailableBrowserVersionString());
        }

        /// Paneldeki düğme tıklamalarını uygulamaya bildirir; uygulama Ses.Cal("tik") çalar.
        const string PanelSesBetigi =
            "(function(){if(window.__gmSes||!window.chrome||!chrome.webview)return;window.__gmSes=1;" +
            "document.addEventListener('click',function(e){var t=e.target&&e.target.closest&&e.target.closest(" +
            "'button,a,.tab,.btn,.ibtn,.acc-dot,[role=button],input[type=checkbox],input[type=radio],label.switch,label.radcard,select,summary');" +
            "if(t)chrome.webview.postMessage('gm-tik');},true);})();";

        /// Bulut paneli tehlikeyi window.Hava.bildir ile haber verir (Android'deki gibi).
        const string UyariBetigi =
            "(function(){if(window.Hava||!window.chrome||!chrome.webview)return;" +
            "window.Hava={bildir:function(s,b){chrome.webview.postMessage('gm-uyari|'+(s|0)+'|'+b);}};})();";

        [MethodImpl(MethodImplOptions.NoInlining)]
        public static Control Sayfa(string url, Color arka, Action<int, string> uyari)
        {
            var wv = new Microsoft.Web.WebView2.WinForms.WebView2();
            wv.CreationProperties = new Microsoft.Web.WebView2.WinForms.CoreWebView2CreationProperties { UserDataFolder = Path.Combine(Ayar.Klasor, "webview2-veri") };
            wv.DefaultBackgroundColor = arka;
            wv.Dock = DockStyle.Fill;
            wv.CoreWebView2InitializationCompleted += (s, e) =>
            {
                if (!e.IsSuccess || wv.CoreWebView2 == null) return;
                wv.CoreWebView2.Settings.IsStatusBarEnabled = false;
                wv.CoreWebView2.Settings.AreDevToolsEnabled = false;
                // Panel içindeki düğmelere de dokunma sesi (Android ve Linux'taki gibi)
                wv.CoreWebView2.AddScriptToExecuteOnDocumentCreatedAsync(PanelSesBetigi);
                if (uyari != null) wv.CoreWebView2.AddScriptToExecuteOnDocumentCreatedAsync(UyariBetigi);
                wv.CoreWebView2.WebMessageReceived += (s2, e2) =>
                {
                    try
                    {
                        string m = e2.TryGetWebMessageAsString();
                        if (m == "gm-tik") Ses.Cal("tik");
                        else if (uyari != null && m != null && m.StartsWith("gm-uyari|"))
                        {
                            string[] p = m.Split(new[] { '|' }, 3);
                            uyari(int.Parse(p[1]), p[2]);
                        }
                    }
                    catch { }
                };
                // İlk sayfa betik kaydı bitmeden yüklenebilir; her yüklemede bir kez daha çalıştır
                // (betik kendini iki kez bağlamaz)
                wv.CoreWebView2.NavigationCompleted += (s2, e2) =>
                {
                    try { wv.CoreWebView2.ExecuteScriptAsync(PanelSesBetigi); if (uyari != null) wv.CoreWebView2.ExecuteScriptAsync(UyariBetigi); } catch { }
                };
                // Panelin dış bağlantıları (GitHub, OTA portalı) varsayılan tarayıcıda açılır
                wv.CoreWebView2.NewWindowRequested += (s2, e2) =>
                {
                    e2.Handled = true;
                    try { Process.Start(new ProcessStartInfo(e2.Uri) { UseShellExecute = true }); } catch { }
                };
            };
            wv.Source = new Uri(url);
            return wv;
        }
    }

    // ================================================================ yeni sürüm denetimi
    static class Guncelleme
    {
        public const string Adres = "https://hava-monitor.web.app/surum.json";
        public const string Indir = "https://hava-monitor.web.app/indir/";

        /// Daha yeni bir Windows sürümü yayınlandıysa numarasını, yoksa null döndürür.
        public static string Denetle()
        {
            try
            {
                ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072;   // TLS 1.2
                using (var w = new WebClient())
                {
                    w.Encoding = Encoding.UTF8;
                    string j = w.DownloadString(Adres + "?t=" + DateTime.UtcNow.Ticks);
                    string v = Json.Str(j, "windows") ?? Json.Str(j, "surum");
                    if (v != null && new Version(v) > typeof(Guncelleme).Assembly.GetName().Version) return v;
                }
            }
            catch { }
            return null;
        }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            // Uygulama saatin yanında zaten çalışıyorsa ikinci kopya açma, onu öne getir
            bool ilk;
            var ac = new EventWaitHandle(false, EventResetMode.AutoReset, "GMAirGuard.PencereyiAc", out ilk);
            if (!ilk) { ac.Set(); return; }
            ServicePointManager.DefaultConnectionLimit = 128;
            Web.Hazirla();
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            // İlk açılış: önce dil seçilir (bir dahaki açılışta hatırlanır)
            if (Ayar.Dil == null)
            {
                using (var d = new DilForm())
                    if (d.ShowDialog() != DialogResult.OK) return;
            }
            bool yeniden;
            do
            {
                Tema.Uygula(Ayar.Aydinlik);
                var f = new MainForm();
                var bekle = ThreadPool.RegisterWaitForSingleObject(ac, (s, z) =>
                {
                    try { f.BeginInvoke(new Action(f.OneGetir)); } catch { }
                }, null, Timeout.Infinite, false);
                Application.Run(f);
                bekle.Unregister(null);
                yeniden = f.YenidenAc;   // Ayarlar'dan dil veya tema değişti: yeniden kur
            } while (yeniden);
            GC.KeepAlive(ac);
        }
    }
}
