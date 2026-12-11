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
[assembly: AssemblyVersion("1.5.1.0")]
[assembly: AssemblyFileVersion("1.5.1.0")]

namespace HavaKurulum
{
    static class Bilgi
    {
        public const string Ad = "GM AirGuard";
        public const string Surum = "1.5.1";
        public const string Yayinci = "Geleceğin Mühendisleri";
        public const string Web = "https://github.com/kivo-sudo/HAVA-internet-control-system";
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

        public static readonly Color Bg = Color.FromArgb(9, 10, 12);
        public static readonly Color Kart = Color.FromArgb(17, 19, 23);
        public static readonly Color Vurgu = Color.FromArgb(45, 212, 191);
        public static readonly Color Yazi = Color.FromArgb(242, 244, 247);
        public static readonly Color Soluk = Color.FromArgb(142, 150, 166);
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
            kt.InvokeMember("Description", BindingFlags.SetProperty, null, k, new object[] { "Hava kalitesi monitörü" });
            kt.InvokeMember("Save", BindingFlags.InvokeMethod, null, k, null);
        }

        public static void Kur(bool masaustu)
        {
            UygulamayiKapat();
            Directory.CreateDirectory(Bilgi.Klasor);
            using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("HavaMonitor.exe"))
            {
                if (s == null) throw new Exception("Kurulum dosyası bozuk (uygulama bulunamadı).");
                using (var f = File.Create(Bilgi.Exe)) s.CopyTo(f);
            }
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
        bool bitti;

        public Sihirbaz()
        {
            Text = Bilgi.Ad + " Kurulumu";
            try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
            ClientSize = new Size(500, 300);
            FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; MinimizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            BackColor = Bilgi.Bg; ForeColor = Bilgi.Yazi; Font = new Font("Segoe UI", 10f);

            var serit = new Panel { Location = new Point(0, 0), Size = new Size(500, 6), BackColor = Bilgi.Vurgu };
            baslik.SetBounds(28, 30, 450, 34); baslik.Font = new Font("Segoe UI Semibold", 16f);
            baslik.Text = Bilgi.Ad + " " + Bilgi.Surum;
            aciklama.SetBounds(30, 72, 440, 70); aciklama.ForeColor = Bilgi.Soluk;
            bool kurulu = File.Exists(Bilgi.Exe);
            aciklama.Text = kurulu
                ? "Bilgisayarınızda GM AirGuard zaten kurulu. \"Güncelle\"ye basarak bu sürümü kurabilirsiniz; ayarlarınız korunur."
                : "Hava kalitesi cihazınızı yerel ağda veya internetten izlemek için uygulama bilgisayarınıza kurulacak. Yönetici izni gerekmez.";

            chkMasaustu.SetBounds(30, 150, 440, 26); chkMasaustu.Text = "Masaüstüne kısayol oluştur"; chkMasaustu.Checked = true;
            chkBaslat.SetBounds(30, 150, 440, 26); chkBaslat.Text = "GM AirGuard'ı şimdi başlat"; chkBaslat.Checked = true; chkBaslat.Visible = false;
            bar.SetBounds(30, 186, 440, 8); bar.Style = ProgressBarStyle.Marquee; bar.Visible = false;

            Stil(btnAna, kurulu ? "Güncelle" : "Kur", true); btnAna.SetBounds(330, 236, 140, 40);
            Stil(btnIptal, "İptal", false); btnIptal.SetBounds(180, 236, 140, 40);
            var link = new LinkLabel { Text = "Geleceğin Mühendisleri · GitHub", Location = new Point(30, 205), AutoSize = true, LinkColor = Bilgi.Vurgu, ActiveLinkColor = Bilgi.Yazi };
            link.LinkClicked += delegate { try { Process.Start(Bilgi.Web); } catch { } };

            btnIptal.Click += delegate { Close(); };
            btnAna.Click += delegate { AnaDugme(); };
            Controls.AddRange(new Control[] { serit, baslik, aciklama, chkMasaustu, chkBaslat, bar, btnAna, btnIptal, link });
            AcceptButton = btnAna; CancelButton = btnIptal;
        }

        void Stil(Button b, string t, bool birincil)
        {
            b.Text = t; b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderColor = Bilgi.Vurgu;
            b.BackColor = birincil ? Bilgi.Vurgu : Bilgi.Kart; b.ForeColor = birincil ? Bilgi.Bg : Bilgi.Yazi;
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
            btnAna.Enabled = false; btnIptal.Enabled = false; chkMasaustu.Enabled = false; bar.Visible = true;
            aciklama.Text = "Kuruluyor…";
            Application.DoEvents();
            try
            {
                Islem.Kur(chkMasaustu.Checked);
                bitti = true;
                bar.Visible = false; chkMasaustu.Visible = false; chkBaslat.Visible = true;
                baslik.Text = "Kurulum tamamlandı";
                aciklama.Text = "GM AirGuard'ı Başlat menüsünden" + (chkMasaustu.Checked ? " veya masaüstündeki simgeden" : "") +
                                " açabilirsiniz. Kaldırmak için: Ayarlar > Uygulamalar > GM AirGuard.";
                btnAna.Text = "Bitir"; btnAna.Enabled = true; btnIptal.Visible = false;
            }
            catch (Exception ex)
            {
                bar.Visible = false;
                aciklama.Text = "Kurulum yapılamadı: " + ex.Message;
                aciklama.ForeColor = Color.FromArgb(239, 68, 68);
                btnAna.Text = "Tekrar dene"; btnAna.Enabled = true; btnIptal.Enabled = true; chkMasaustu.Enabled = true;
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
                if (!sessiz && MessageBox.Show("GM AirGuard bilgisayarınızdan kaldırılsın mı?", "GM AirGuard",
                        MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return 1;
                Islem.Kaldir();
                if (!sessiz) MessageBox.Show("GM AirGuard kaldırıldı.", "GM AirGuard", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return 0;
            }
            if (sessiz) { Islem.Kur(true); return 0; }
            Application.Run(new Sihirbaz());
            return 0;
        }
    }
}
