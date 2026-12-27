// Render the same insignia, firs and tank as the Windows launcher at the
// native size of each Store surface. Only PNGs go into the game package.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;

namespace ForestPatrol
{
    static class StoreArtwork
    {
        static readonly Color Ink = Color.FromArgb(15,26,22);
        static readonly Color Gold = Color.FromArgb(255,201,102);
        static readonly Color Paper = Color.FromArgb(246,241,215);
        static void Center(Graphics g,string text, int w, float y, float size,
            Color color, bool bold)
        {
            using (var label=new Font(bold?"Segoe UI":"Consolas",size,
                bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))
            using (var brush=new SolidBrush(color))
            using (var align=new StringFormat {Alignment=StringAlignment.Center,LineAlignment=StringAlignment.Center})
                g.DrawString(text,label,brush,new PointF(w*.5f,y),align);
        }

        static void Draw(string file,int w,int h,bool artwork,bool type)
        {
            using (var bitmap=new Bitmap(w,h,PixelFormat.Format32bppArgb))
            using (var g=Graphics.FromImage(bitmap))
            {
                g.SmoothingMode=SmoothingMode.AntiAlias;
                g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                g.Clear(Ink);
                if (!artwork) Launcher.Insignia(g,w*.5f,h*.5f,w*.372f);
                else
                {
                    using (var sky=new LinearGradientBrush(new Point(0,0),new Point(0,h),
                        Color.FromArgb(23,48,38),Color.FromArgb(189,132,60)))
                    {
                        sky.InterpolationColors=new ColorBlend {
                            Positions=new[]{0f,.26f,.55f,.76f,1f},
                            Colors=new[]{Ink,Color.FromArgb(34,62,48),Color.FromArgb(163,156,91),
                                Color.FromArgb(255,209,117),Color.FromArgb(156,99,38)}
                        };
                        g.FillRectangle(sky,0,0,w,h);
                    }
                    float edge=Math.Min(w,h), ground=h*.838f;
                    using (var sun=new SolidBrush(Color.FromArgb(255,224,148)))
                        g.FillEllipse(sun,w*.55f-edge*.202f,h*.606f-edge*.202f,edge*.404f,edge*.404f);

                    var random=new Random(1944);
                    Color[] layers={Color.FromArgb(156,148,86),Color.FromArgb(105,116,73),
                        Color.FromArgb(61,86,59),Color.FromArgb(34,56,41),Ink};
                    for(int i=0;i<layers.Length;++i)
                    using (var brush=new SolidBrush(layers[i]))
                    {
                        int floor=(int)(ground-h*(4-i)*.038);
                        for(int x=0;x<w+edge*.1;x+=random.Next((int)(edge*.014),(int)(edge*.059)))
                        {
                            double side=Math.Abs(x/(double)w-.5)*2.0;
                            if(i>=3 && side<.63+.18*(i-3)) continue;
                            int tall=(int)(h*(.064+.112*random.NextDouble()+
                                Math.Max(0,side-.51)*(.8+.22*i)*(.54+.64*random.NextDouble())));
                            Launcher.Fir(g,brush,random,x,floor,tall);
                        }
                        g.FillRectangle(brush,0,floor,w,h-floor);
                    }
                    using (var land=new SolidBrush(Ink))
                        g.FillPolygon(land,new[]{new PointF(0,ground-h*.012f),
                            new PointF(w*.5f,ground),new PointF(w*.79f,ground-h*.018f),
                            new PointF(w,ground-h*.129f),new PointF(w,h),new PointF(0,h)});
                    float k=edge*.0041f;
                    g.TranslateTransform(w*.51f-k*(387+89),ground-k*(64+89));
                    g.ScaleTransform(k,k);
                    Launcher.Sherman(g);
                    g.ResetTransform();
                    if(type)
                    {
                        Launcher.Insignia(g,w*.5f,h*.111f,edge*.044f);
                        Center(g,"ARDENNES",w,h*.255f,edge*.143f,Paper,true);
                        Center(g,"F O R E S T   P A T R O L",w,h*.356f,edge*.042f,Gold,false);
                    }
                }
                bitmap.Save(file,ImageFormat.Png);
            }
        }

        public static void Main(string[] args)
        {
            foreach (var n in new[]{44,100,150,480})
                Draw(Path.Combine(args[0],"Badge"+n+".png"),n,n,false,false);
            Draw(Path.Combine(args[0],"Splash.png"),1920,1080,true,false);
            Draw(Path.Combine(args[1],"Poster.png"),1440,2160,true,true);
            Draw(Path.Combine(args[1],"Square.png"),2160,2160,true,true);
            Draw(Path.Combine(args[1],"Hero.png"),3840,2160,true,false);
            Draw(Path.Combine(args[1],"TitledHero.png"),1920,1080,true,true);
            Draw(Path.Combine(args[1],"FeaturedSquare.png"),1080,1080,true,false);
        }
    }
}
