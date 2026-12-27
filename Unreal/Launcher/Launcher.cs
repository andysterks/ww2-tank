using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Net;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly:System.Reflection.AssemblyTitle("Ardennes | Forest Patrol")]
[assembly:System.Reflection.AssemblyProduct("Forest Patrol Launcher")]
[assembly:System.Reflection.AssemblyVersion("1.0.0.0")]

namespace ForestPatrol
{
    sealed class Launcher : Form
    {
        static readonly Color Gold = Color.FromArgb(255,201,102);
        static readonly Color Ivory = Color.FromArgb(243,241,218);
        static readonly Color Muted = Color.FromArgb(172,190,171);
        static readonly Color Dark = Color.FromArgb(15,26,22);
        readonly Label title, detail, local;
        readonly Button primary, fallback;
        readonly Panel track, progress;
        readonly CheckBox shortcut;
        readonly string path;
        readonly Store store;
        CancellationTokenSource running;
        Action action;
        bool playOnCancel;

        bool InGame()
        {
            bool found = false;
            foreach (string name in new[] {"ForestPatrol","ForestPatrol-Win64-Shipping"})
                foreach (Process p in Process.GetProcessesByName(name))
                    using (p)
                    {
                        try
                        {
                            if (!p.HasExited && store.OwnsExecutable(p.MainModule.FileName)) found=true;
                        }
                        catch (InvalidOperationException) { } // The game closed while we looked.
                        catch (System.ComponentModel.Win32Exception) { found=true; }
                    }
            return found;
        }
        Label Copy(string content, int x,int y,int width, float size,Color text,bool bold)
        {
            var label = new Label { Text=content, ForeColor=text, Location=new Point(x,y), Width=width,
                Height=34, Font=new Font("Segoe UI",size,bold ? FontStyle.Bold : FontStyle.Regular,GraphicsUnit.Pixel) };
            Controls.Add(label);
            return label;
        }
        Button Choice(int x, int width, bool strong)
        {
            var b = new Button { Width=width, Height=43, Location=new Point(x,305),
                FlatStyle=FlatStyle.Flat, Cursor=Cursors.Hand, UseVisualStyleBackColor=false,
                ForeColor=strong ? Dark : Ivory, BackColor=strong ? Gold : Color.FromArgb(44,62,50),
                Font=new Font("Segoe UI",15f,FontStyle.Bold,GraphicsUnit.Pixel), Visible=false };
            b.FlatAppearance.BorderSize=0;
            Controls.Add(b);
            return b;
        }
        public Launcher()
        {
            Text="Ardennes  |  Forest Patrol";
            AutoScaleMode=AutoScaleMode.None;
            ClientSize=new Size(660,399);
            FormBorderStyle=FormBorderStyle.FixedSingle;
            MaximizeBox=false;
            StartPosition=FormStartPosition.CenterScreen;
            BackColor=Dark;
            DoubleBuffered=true;
            Icon=CreateInsignia();
            path=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "ForestPatrol","Windows");
            store=new Store(path,Release.Resource("Release.pub"));
            title=Copy("",34,187,600,23,Ivory,true);
            detail=Copy("",35,232,592,15,Muted,false);
            detail.Height=53;
            local=Copy("",35,359,400,13,Muted,false);
            track=new Panel{BackColor=Color.FromArgb(50,68,55),Location=new Point(37,279),Width=586,Height=5};
            progress=new Panel {BackColor=Gold,Width=0,Height=5};
            track.Controls.Add(progress);
            Controls.Add(track);
            primary=Choice(37,211,true);
            fallback=Choice(259,211,false);
            shortcut=new CheckBox { Text="Create a desktop shortcut", Location=new Point(272,306),
                Size=new Size(318,41), ForeColor=Ivory, Checked=true, Visible=false, Cursor=Cursors.Hand,
                Font=new Font("Segoe UI",14f,GraphicsUnit.Pixel) };
            Controls.Add(shortcut);
            primary.Click+=(s,e)=>{ if(action!=null) action(); };
            fallback.Click+=(s,e)=>{
                if (running!=null) { playOnCancel=true; running.Cancel(); }
                else Play(store.Best());
            };
            var terms=new LinkLabel { Location=new Point(506,357),Width=125,Height=28,Text="Playtest terms",
                LinkColor=Gold, ActiveLinkColor=Ivory, TextAlign=ContentAlignment.TopRight,
                Font=new Font("Segoe UI",13f,GraphicsUnit.Pixel) };
            terms.LinkClicked+=(s,e)=>MessageBox.Show(this,Release.Resource("Playtest.txt"),
                "Forest Patrol   /   Playtest terms", MessageBoxButtons.OK, MessageBoxIcon.Information);
            Controls.Add(terms);
            Shown+=(s,e)=>Begin();
            FormClosing+=(s,e)=>{ if (running!=null) { e.Cancel=true; playOnCancel=false; running.Cancel(); } };
        }

        internal static void Insignia(Graphics g, float x,float y,float r)
        {
            // A solid US vehicle marking. Walk the outer and inner points in
            // perimeter order so there are no crossing lines or enclosing ring.
            using(var paint=new SolidBrush(Ivory))
            {
                var corners=new PointF[10];
                for(int i=0;i<corners.Length;++i)
                {
                    double a=i*Math.PI/5-Math.PI/2;
                    float radius=(i%2==0?r:r*.39f);
                    corners[i]=new PointF(x+radius*(float)Math.Cos(a),y+r*.069f+radius*(float)Math.Sin(a));
                }
                g.FillPolygon(paint,corners);
            }
        }
        static Icon CreateInsignia()
        {
            using (var bitmap=new Bitmap(48,48))
            using (var g=Graphics.FromImage(bitmap))
            {
                g.Clear(Dark);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                Insignia(g,24,24,20);
                IntPtr handle=bitmap.GetHicon();
                try { return (Icon)Icon.FromHandle(handle).Clone(); }
                finally { DestroyIcon(handle); }
            }
        }
        [System.Runtime.InteropServices.DllImport("user32.dll")]
        static extern bool DestroyIcon(IntPtr icon);

        internal static void Fir(Graphics g,Brush ink,Random rng,int x,int baseY,int height)
        {
            g.FillRectangle(ink,x-1,baseY-height+8,2,height);
            int count=7+height/21;
            for(int i=0;i<count;i++)
            {
                float t=i/(float)count;
                float y=baseY-height+height*t*.84f;
                float width=height*(.031f+t*.137f);
                float length=height*(.11f+t*.12f);
                foreach(float side in new[]{1f,-1f})
                {
                    float w=side*width*rng.Next(78,120)/100f;
                    float tip=y+length*rng.Next(82,118)/100f;
                    g.FillPolygon(ink,new[]{new PointF(x,y),new PointF(x+.52f*w,y+length*.55f),
                        new PointF(x+.44f*w,y+length*.52f),new PointF(x+w,tip),
                        new PointF(x+.62f*w,tip-length*.14f),new PointF(x+.68f*w,tip),
                        new PointF(x,tip-length*.23f)});
                }
            }
        }

        internal static void Sherman(Graphics g)
        {
            // A side view of the three bogies, welded glacis and cupola.
            using(var steel=new SolidBrush(Color.FromArgb(30,44,33)))
            using(var shadow=new SolidBrush(Dark))
            using(var rim=new Pen(Color.FromArgb(107,118,74),1.6f))
            using(var track=new Pen(Dark,6))
            {
                g.TranslateTransform(387,64);
                g.FillPolygon(steel,new[]{new Point(27,64),new Point(65,32),new Point(170,32),
                    new Point(174,53),new Point(163,69),new Point(40,69)});
                g.FillRectangle(steel,32,52,152,8);
                g.DrawLine(rim,34,56,66,33);
                g.DrawLine(rim,66,33,170,33);
                g.FillRectangle(shadow,81,28,56,6);
                g.FillEllipse(steel,72,5,72,30);
                g.FillRectangle(steel,82,11,64,17);
                g.FillRectangle(steel,114,1,19,7);
                g.FillRectangle(steel,111,0,24,3);
                g.FillRectangle(steel,69,12,12,17);
                g.FillRectangle(steel,0,16,78,5);
                g.FillRectangle(steel,52,15,22,7);
                g.DrawLine(rim,0,16,55,16);
                g.DrawLine(rim,132,7,137,-17);
                g.FillPolygon(shadow,new[]{new Point(29,60),new Point(178,60),new Point(156,86),new Point(54,86)});
                g.DrawPolygon(track,new[]{new Point(34,64),new Point(170,64),new Point(154,84),new Point(54,84)});
                for(int i=0;i<3;i++)
                {
                    int x=53+i*35;
                    g.FillRectangle(steel,x+6,61,19,11);
                    foreach(int u in new[]{x,x+17}) g.FillEllipse(steel,u,69,14,14);
                }
                g.FillRectangle(shadow,143,39,21,9);
                for(int i=0;i<5;i++) g.FillRectangle(steel,144+4*i,39,2,9);
                Insignia(g,105,18,8);
                g.ResetTransform();
            }
        }
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            var g=e.Graphics;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var sky=new LinearGradientBrush(new Point(0,0),new Point(565,115),
                Color.FromArgb(23,44,35),Color.FromArgb(220,193,116)))
                g.FillRectangle(sky,0,0,660,162);
            var rng=new Random(1944);
            using(var sun=new SolidBrush(Color.FromArgb(246,219,149)))
                g.FillEllipse(sun,431,22,78,78);
            for(int layer=0;layer<4;++layer)
            {
                using(var brush=new SolidBrush(new[]{Color.FromArgb(151,150,94),Color.FromArgb(105,124,83),
                    Color.FromArgb(63,89,64),Color.FromArgb(30,51,39)}[layer]))
                    for(int x=280;x<700;x+=rng.Next(7,16))
                    {
                        int h=rng.Next(29,64)+Math.Min(98,Math.Max(0,Math.Abs(x-464)-92)*2);
                        if (layer==3 && x>345 && x<585) continue;
                        Fir(g,brush,rng,x,116+layer*15,h);
                    }
            }
            using(var shade=new LinearGradientBrush(new Point(0,0),new Point(412,0),
                Color.FromArgb(20,40,32),Color.Transparent))
            {
                shade.InterpolationColors=new ColorBlend { Positions=new[]{0f,.56f,1f},
                    Colors=new[]{Color.FromArgb(19,38,31),Color.FromArgb(28,53,42),Color.FromArgb(0,23,40,32)} };
                g.FillRectangle(shade,0,0,410,161);
            }
            using(var dark=new SolidBrush(Dark))
            {
                g.FillRectangle(dark,0,162,660,237);
                g.FillPolygon(dark,new[]{new Point(255,162),new Point(402,151),new Point(536,149),new Point(660,138),new Point(660,162)});
            }
            Sherman(g);
            using(var gold=new SolidBrush(Gold))
            using(var light=new SolidBrush(Ivory))
            using(var heading=new Font("Segoe UI",43,FontStyle.Bold,GraphicsUnit.Pixel))
            using(var caption=new Font("Consolas",17,FontStyle.Regular,GraphicsUnit.Pixel))
            {
                Insignia(g,52,41,15);
                g.DrawString("BELGIUM  /  DECEMBER 1944",caption,gold,79,31);
                g.DrawString("ARDENNES",heading,light,29,54);
                g.DrawString("F O R E S T   P A T R O L",caption,gold,34,118);
                g.FillRectangle(gold,0,160,660,2);
            }
        }
        void Status(string heading,string message)
        {
            title.Text=heading;
            detail.Text=message;
            var installed=store.Best();
            local.Text=installed==null ? "WINDOWS  /  64-BIT" : "INSTALLED   /   " + installed.Build.Number;
        }
        void Prompt(string caption,Action next,bool available)
        {
            action=next;
            primary.Text=caption;
            primary.Visible=true;
            AcceptButton=primary;
            fallback.Text="Play installed version";
            fallback.Visible=available;
        }
        void Begin()
        {
            shortcut.Visible=false;
            if (InGame())
            {
                Status("Forest Patrol is running","Use Alt + Tab to return to the game. To update, exit the game and select Check again.");
                Prompt("Check again",Begin,false);
                return;
            }
            var version=store.Best();
            if (version==null)
            {
                Status("Install Forest Patrol","By selecting Install and play you agree to the playtest terms. Includes wartime violence and loud impacts. Updates are checked at launch.");
                Prompt("Install and play",RefreshGame,false);
                shortcut.Visible=true;
                return;
            }
            var args=Environment.GetCommandLineArgs();
            if (Array.IndexOf(args,"--previous")>=0 && store.Load(true)!=null) Play(store.Load(true));
            else if (Array.IndexOf(args,"--offline")>=0) Play(version);
            else RefreshGame();
        }
        void Play(Installed build)
        {
            if (build==null || InGame()) { Begin(); return; }
            try
            {
                var start = new ProcessStartInfo(build.Executable);
                start.WorkingDirectory=Path.GetDirectoryName(build.Executable);
                start.UseShellExecute=false;
                using (var child=Process.Start(start)) { }
                Close();
            }
            catch (Exception)
            {
                var previous=store.Load(true);
                Status("Unable to start Forest Patrol","Close other copies of the game and check the installation folder.");
                if (previous!=null && previous.DirectoryName!=build.DirectoryName)
                    Prompt("Play previous version",()=>Play(previous),false);
                else Prompt("Try again",Begin,false);
            }
        }
        async void RefreshGame()
        {
            if (running!=null) return;
            var installed=store.Best();
            primary.Visible=false;
            bool addShortcut=installed==null && shortcut.Checked;
            shortcut.Visible=false;
            action=null;
            fallback.Visible=installed!=null;
            fallback.Text="Play installed version";
            playOnCancel=false;
            Status("Checking for updates","Contacting GitHub Releases...");
            progress.Width=0;
            var cancellation = new CancellationTokenSource();
            running=cancellation;
            Installed next=null;
            Exception issue=null;
            try
            {
                var token = cancellation.Token;
                Release release=await Task.Run(()=>GitHub.Check(token));
                if (!store.Needed(release)) next=installed;
                else
                {
                    if (InGame()) throw new IOException("Game already running.");
                    Status("Downloading Forest Patrol  " + release.Number,"Downloading the Windows build...");
                    int last=-1;
                    Action<long,long> onProgress=(n,total)=>{
                        int pct=n<0?101:(int)(100*n/total);
                        if (pct==last) return;
                        last=pct;
                        BeginInvoke(new Action(()=>{
                            if (running!=cancellation) return;
                            progress.Width=track.Width*Math.Min(pct,100)/100;
                            detail.Text=n<0 ? "Verified. Preparing the new installation..." :
                                string.Format("{0} MB of {1} MB    /    {2}%",n/1048576,total/1048576,pct);
                        }));
                    };
                    next=await Task.Run(()=>GitHub.Read(release.Url,token,
                        input=>store.Install(release,input,onProgress,token,InGame)));
                }
            }
            catch (Exception error) { issue=error; }
            running=null;
            bool stopped=cancellation.IsCancellationRequested;
            cancellation.Dispose();
            if (stopped && !playOnCancel) { Close(); return; }
            if (stopped) { Play(store.Best()); return; }
            if (issue!=null)
            {
                progress.Width=0;
                if (InGame()) { Begin(); return; }
                bool rejected=issue is InvalidDataException || issue is System.Security.Cryptography.CryptographicException;
                Status(rejected ? "Update rejected" : "Update unavailable",
                    (rejected ? "The download could not be verified." : "Check your connection and available disk space.") +
                    (installed!=null ? " Your installed game is still available." : " Try again to download the game."));
                Prompt("Try again",RefreshGame,installed!=null);
                shortcut.Visible=installed==null;
                return;
            }
            if (addShortcut)
            {
                try { Shortcut.Create(path,Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),Application.ExecutablePath); }
                catch (Exception)
                {
                    MessageBox.Show(this,"The game is installed. The desktop shortcut could not be added. Keep this launcher to get updates.",
                        "Forest Patrol",MessageBoxButtons.OK,MessageBoxIcon.Information);
                }
            }
            Play(next);
        }
        [STAThread]
        static void Main()
        {
            ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            bool owner;
            using (var guard=new Mutex(true,@"Local\ForestPatrol-Update-1",out owner))
            {
                if (!owner) return;
                try { Application.Run(new Launcher()); }
                catch (Exception) { MessageBox.Show("The launcher could not open the game folder. Check your local storage.","Forest Patrol"); }
            }
        }
    }
}
