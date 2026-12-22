// GM AirGuard - Windows kurulum sihirbazı
// İçine gömülü HavaMonitor.exe'yi kullanıcının klasörüne kurar (yönetici izni gerekmez):
//   %LOCALAPPDATA%\Programs\Hava Monitoru\HavaMonitor.exe
// Başlat menüsü + (isteğe bağlı) masaüstü kısayolu oluşturur ve
// "Ayarlar > Uygulamalar" listesine kaldırma kaydı ekler.
// "Kaldir.exe /kaldir" ile tamamen kaldırır.

using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Windows.Forms;
using Microsoft.Win32;

[assembly: AssemblyTitle("GM AirGuard Kurulumu")]
[assembly: AssemblyProduct("GM AirGuard")]
[assembly: AssemblyCompany("Geleceğin Mühendisleri")]
[assembly: AssemblyVersion("1.9.0.0")]
[assembly: AssemblyFileVersion("1.9.0.0")]

namespace HavaKurulum
{
    static class Bilgi
    {
        public const string Ad = "GM AirGuard";
        public const string Surum = "1.9.0";
        public const string Yayinci = "Geleceğin Mühendisleri";
        public const string Web = "https://github.com/kivo-sudo/GM-AirGuard";
        public const string RegYol = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\HavaMonitor";
        public static string Klasor { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Programs\Hava Monitoru"); } }
        public static string Exe { get { return Path.Combine(Klasor, "HavaMonitor.exe"); } }
        public static string Kaldirici { get { return Path.Combine(Klasor, "Kaldir.exe"); } }
        public static string BaslatKisayol { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs), Ad + ".lnk"); } }
        public static string MasaustuKisayol { get { return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), Ad + ".lnk"); } }
        // Eski adla (Hava Monitörü) kalmış kısayollar: güncellemede ve kaldırmada silinir
        public static string[] EskiKisayollar { get { return new[] {
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs), "Hava Monit\u00f6r\u00fc.lnk"),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Hava Monit\u00f6r\u00fc.lnk") }; } }

        public static readonly Color Bg = Color.FromArgb(13, 13, 15);
        public static readonly Color Kart = Color.FromArgb(23, 23, 26);
        public static readonly Color Vurgu = Color.FromArgb(255, 90, 54);   // kapak görselinin turuncusu
        public static readonly Color Yazi = Color.FromArgb(242, 244, 247);
        public static readonly Color Soluk = Color.FromArgb(142, 150, 166);
    }

    // Dil: uygulamanın kayıtlı seçimi (%LOCALAPPDATA%\HavaMonitor\dil.txt), yoksa Windows'un dili
    static class Dil
    {
        static readonly string Dosya = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"HavaMonitor\dil.txt");
        public static bool En;
        static Dil()
        {
            string d = null;
            try { if (File.Exists(Dosya)) d = File.ReadAllText(Dosya).Trim(); } catch { }
            En = d == "en" || (d != "tr" && System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName != "tr");
        }
        public static string T(string tr, string en) { return En ? en : tr; }
        public static void Kaydet()
        {
            try { Directory.CreateDirectory(Path.GetDirectoryName(Dosya)); File.WriteAllText(Dosya, En ? "en" : "tr"); } catch { }
        }
    }

    static class Islem
    {
        public static void UygulamayiKapat()
        {
            foreach (var p in Process.GetProcessesByName("HavaMonitor"))
            {
                try
                {
                    string yol = "";
                    try { yol = p.MainModule.FileName; } catch { }
                    if (yol.Length == 0 || yol.StartsWith(Bilgi.Klasor, StringComparison.OrdinalIgnoreCase))
                    { p.CloseMainWindow(); if (!p.WaitForExit(3000)) p.Kill(); }
                }
                catch { }
            }
        }

        static void Kisayol(string lnk, string hedef)
        {
            Type t = Type.GetTypeFromProgID("WScript.Shell");
            object sh = Activator.CreateInstance(t);
            object k = t.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, sh, new object[] { lnk });
            Type kt = k.GetType();
            kt.InvokeMember("TargetPath", BindingFlags.SetProperty, null, k, new object[] { hedef });
            kt.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, k, new object[] { Path.GetDirectoryName(hedef) });
            kt.InvokeMember("Description", BindingFlags.SetProperty, null, k, new object[] { Dil.T("Hava kalitesi monitörü", "Air quality monitor") });
            kt.InvokeMember("Save", BindingFlags.InvokeMethod, null, k, null);
        }

        public static void Kur(bool masaustu)
        {
            UygulamayiKapat();
            Directory.CreateDirectory(Bilgi.Klasor);
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("HavaMonitor.exe"))
            {
                if (s == null) throw new Exception(Dil.T("Kurulum dosyası bozuk (uygulama bulunamadı).", "The setup file is damaged (the app is missing)."));
                using (var f = File.Create(Bilgi.Exe)) s.CopyTo(f);
            }
            // Uygulama içi panel için Microsoft WebView2 DLL'leri (uygulamanın yanına)
            string yukleyici = Environment.Is64BitOperatingSystem ? "wv2_loader_x64.dll" : "wv2_loader_x86.dll";
            foreach (var d in new[] { new[] { "wv2_core.dll", "Microsoft.Web.WebView2.Core.dll" },
                                      new[] { "wv2_winforms.dll", "Microsoft.Web.WebView2.WinForms.dll" },
                                      new[] { yukleyici, "WebView2Loader.dll" } })
                using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(d[0]))
                    if (s != null) using (var f = File.Create(Path.Combine(Bilgi.Klasor, d[1]))) s.CopyTo(f);
            string ben = Assembly.GetExecutingAssembly().Location;
            if (!string.Equals(Path.GetFullPath(ben), Path.GetFullPath(Bilgi.Kaldirici), StringComparison.OrdinalIgnoreCase))
                File.Copy(ben, Bilgi.Kaldirici, true);

            foreach (var l in Bilgi.EskiKisayollar)
                try { if (File.Exists(l)) File.Delete(l); } catch { }
            Kisayol(Bilgi.BaslatKisayol, Bilgi.Exe);
            if (masaustu) Kisayol(Bilgi.MasaustuKisayol, Bilgi.Exe);
            else if (File.Exists(Bilgi.MasaustuKisayol)) File.Delete(Bilgi.MasaustuKisayol);

            using (var r = Registry.CurrentUser.CreateSubKey(Bilgi.RegYol))
            {
                r.SetValue("DisplayName", Bilgi.Ad);
                r.SetValue("DisplayVersion", Bilgi.Surum);
                r.SetValue("Publisher", Bilgi.Yayinci);
                r.SetValue("DisplayIcon", Bilgi.Exe);
                r.SetValue("InstallLocation", Bilgi.Klasor);
                r.SetValue("URLInfoAbout", Bilgi.Web);
                r.SetValue("UninstallString", "\"" + Bilgi.Kaldirici + "\" /kaldir");
                r.SetValue("NoModify", 1, RegistryValueKind.DWord);
                r.SetValue("NoRepair", 1, RegistryValueKind.DWord);
                long kb = (new FileInfo(Bilgi.Exe).Length + new FileInfo(Bilgi.Kaldirici).Length) / 1024 + 1;
                r.SetValue("EstimatedSize", (int)kb, RegistryValueKind.DWord);
            }
        }

        public static void Kaldir()
        {
            UygulamayiKapat();
            foreach (var l in new[] { Bilgi.BaslatKisayol, Bilgi.MasaustuKisayol }.Concat(Bilgi.EskiKisayollar))
                try { if (File.Exists(l)) File.Delete(l); } catch { }
            try { Registry.CurrentUser.DeleteSubKeyTree(Bilgi.RegYol); } catch { }
            try { if (File.Exists(Bilgi.Exe)) File.Delete(Bilgi.Exe); } catch { }
            // Çalışan Kaldir.exe kendini silemez: kısa bir gecikmeyle klasörü sil
            var psi = new ProcessStartInfo("cmd.exe",
                "/c ping 127.0.0.1 -n 3 > nul & rmdir /s /q \"" + Bilgi.Klasor + "\"")
            { CreateNoWindow = true, UseShellExecute = false, WindowStyle = ProcessWindowStyle.Hidden };
            Process.Start(psi);
        }
    }

    class Sihirbaz : Form
    {
        readonly Label baslik = new Label();
        readonly Label aciklama = new Label();
        readonly CheckBox chkMasaustu = new CheckBox();
        readonly CheckBox chkBaslat = new CheckBox();
        readonly Button btnAna = new Button();
        readonly Button btnIptal = new Button();
        readonly ProgressBar bar = new ProgressBar();
        readonly LinkLabel dilLink = new LinkLabel();
        bool bitti, kurulu, hata;
        string hataMetni;

        public Sihirbaz()
        {
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(500, 300);
            FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; MinimizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Bilgi.Bg; ForeColor = Bilgi.Yazi; Font = new Font("Segoe UI", 10f);

            var serit = new Panel { Location = new Point(0, 0), Size = new Size(500, 6), BackColor = Bilgi.Vurgu };
            baslik.SetBounds(28, 30, 340, 34); baslik.Font = new Font("Segoe UI Semibold", 16f);
            aciklama.SetBounds(30, 72, 440, 70); aciklama.ForeColor = Bilgi.Soluk;
            kurulu = File.Exists(Bilgi.Exe);

            chkMasaustu.SetBounds(30, 150, 440, 26); chkMasaustu.Checked = true;
            chkBaslat.SetBounds(30, 150, 440, 26); chkBaslat.Checked = true; chkBaslat.Visible = false;
            bar.SetBounds(30, 186, 440, 8); bar.Style = ProgressBarStyle.Marquee; bar.Visible = false;

            Stil(btnAna, "", true); btnAna.SetBounds(330, 236, 140, 40);
            Stil(btnIptal, "", false); btnIptal.SetBounds(180, 236, 140, 40);
            dilLink.SetBounds(370, 30, 110, 30); dilLink.TextAlign = ContentAlignment.MiddleRight;
            dilLink.LinkColor = Bilgi.Vurgu; dilLink.ActiveLinkColor = Bilgi.Yazi;
            dilLink.LinkClicked += delegate { Dil.En = !Dil.En; Dil.Kaydet(); Metinler(); };
            var link = new LinkLabel { Text = "Geleceğin Mühendisleri · GitHub", Location = new Point(30, 205), AutoSize = true, LinkColor = Bilgi.Vurgu, ActiveLinkColor = Bilgi.Yazi };
            link.LinkClicked += delegate { try { Process.Start(Bilgi.Web); } catch { } };

            btnIptal.Click += delegate { Close(); };
            btnAna.Click += delegate { AnaDugme(); };
            Controls.AddRange(new Control[] { serit, baslik, aciklama, chkMasaustu, chkBaslat, bar, btnAna, btnIptal, link, dilLink });
            AcceptButton = btnAna; CancelButton = btnIptal;
            Metinler();
        }

        // Bütün yazılar burada: dil değişince yeniden çağrılır
        void Metinler()
        {
            Text = Dil.T(Bilgi.Ad + " Kurulumu", Bilgi.Ad + " Setup");
            dilLink.Text = Dil.En ? "Türkçe" : "English";
            chkMasaustu.Text = Dil.T("Masaüstüne kısayol oluştur", "Create a desktop shortcut");
            chkBaslat.Text = Dil.T("GM AirGuard'ı şimdi başlat", "Start GM AirGuard now");
            btnIptal.Text = Dil.T("İptal", "Cancel");
            if (bitti)
            {
                baslik.Text = Dil.T("Kurulum tamamlandı", "Setup complete");
                aciklama.Text = Dil.T("GM AirGuard'ı Başlat menüsünden" + (chkMasaustu.Checked ? " veya masaüstündeki simgeden" : "") +
                                      " açabilirsiniz. Kaldırmak için: Ayarlar > Uygulamalar > GM AirGuard.",
                                      "Open GM AirGuard from the Start menu" + (chkMasaustu.Checked ? " or the desktop icon" : "") +
                                      ". To uninstall: Settings > Apps > GM AirGuard.");
                btnAna.Text = Dil.T("Bitir", "Finish");
            }
            else if (hata)
            {
                baslik.Text = Bilgi.Ad + " " + Bilgi.Surum;
                aciklama.Text = Dil.T("Kurulum yapılamadı: ", "Setup failed: ") + hataMetni;
                btnAna.Text = Dil.T("Tekrar dene", "Try again");
            }
            else
            {
                baslik.Text = Bilgi.Ad + " " + Bilgi.Surum;
                aciklama.Text = kurulu
                    ? Dil.T("Bilgisayarınızda GM AirGuard zaten kurulu. \"Güncelle\"ye basarak bu sürümü kurabilirsiniz; ayarlarınız korunur.",
                            "GM AirGuard is already installed. Press \"Update\" to install this version; your settings are kept.")
                    : Dil.T("Hava kalitesi cihazınızı yerel ağda veya internetten izlemek için uygulama bilgisayarınıza kurulacak. Yönetici izni gerekmez.",
                            "The app will be installed so you can watch your air quality device on your home network or over the internet. No administrator rights needed.");
                btnAna.Text = kurulu ? Dil.T("Güncelle", "Update") : Dil.T("Kur", "Install");
            }
        }

        void Stil(Button b, string t, bool birincil)
        {
            b.Text = t; b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderColor = Bilgi.Vurgu;
            b.BackColor = birincil ? Bilgi.Vurgu : Bilgi.Kart; b.ForeColor = birincil ? Color.White : Bilgi.Yazi;
            b.Font = new Font("Segoe UI Semibold", 10f); b.Cursor = Cursors.Hand;
        }

        void AnaDugme()
        {
            if (bitti)
            {
                if (chkBaslat.Checked) try { Process.Start(Bilgi.Exe); } catch { }
                Close();
                return;
            }
            btnAna.Enabled = false; btnIptal.Enabled = false; chkMasaustu.Enabled = false; bar.Visible = true; dilLink.Enabled = false;
            aciklama.Text = Dil.T("Kuruluyor…", "Installing…");
            Application.DoEvents();
            try
            {
                Islem.Kur(chkMasaustu.Checked);
                bitti = true; hata = false;
                bar.Visible = false; chkMasaustu.Visible = false; chkBaslat.Visible = true;
                btnAna.Enabled = true; btnIptal.Visible = false; dilLink.Enabled = true;
                Metinler();
            }
            catch (Exception ex)
            {
                bar.Visible = false; hata = true; hataMetni = ex.Message;
                aciklama.ForeColor = Color.FromArgb(239, 68, 68);
                btnAna.Enabled = true; btnIptal.Enabled = true; chkMasaustu.Enabled = true; dilLink.Enabled = true;
                Metinler();
            }
        }
    }

    static class Program
    {
        [STAThread]
        static int Main(string[] args)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            bool kaldir = Array.Exists(args, a => a.Equals("/kaldir", StringComparison.OrdinalIgnoreCase));
            bool sessiz = Array.Exists(args, a => a.Equals("/sessiz", StringComparison.OrdinalIgnoreCase));
            if (kaldir)
            {
                if (!sessiz && MessageBox.Show(Dil.T("GM AirGuard bilgisayarınızdan kaldırılsın mı?", "Remove GM AirGuard from this computer?"), "GM AirGuard",
                        MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return 1;
                Islem.Kaldir();
                if (!sessiz) MessageBox.Show(Dil.T("GM AirGuard kaldırıldı.", "GM AirGuard has been removed."), "GM AirGuard", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return 0;
            }
            if (sessiz) { Islem.Kur(true); return 0; }
            Application.Run(new Sihirbaz());
            return 0;
        }
    }
}
