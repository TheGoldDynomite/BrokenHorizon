using System.Drawing.Drawing2D;
using System.Drawing.Text;

namespace BrokenHorizonLauncher;

// A deterministic landscape drawn once on startup.
internal static class HorizonArt
{
    internal static Bitmap Draw()
    {
        var art = new Bitmap(1800, 600);
        using var g = Graphics.FromImage(art);
        g.ScaleTransform(2, 2);
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
        var random = new Random(192);
        Color Ink(string color) => ColorTranslator.FromHtml("#" + color);
        using var sky = new LinearGradientBrush(new Point(0, 0), new Point(0, 220), Ink("354755"), Ink("FFA162"));
        g.FillRectangle(sky, 0, 0, 900, 300);
        using var sun = new SolidBrush(Ink("FFE4A0"));
        g.FillEllipse(sun, 556, 84, 116, 116);
        for (int i = 0; i < 95; ++i)
        {
            using var mist = new SolidBrush(Color.FromArgb(random.Next(4, 25), Ink(i % 2 == 0 ? "FFDDAC" : "283C43")));
            g.FillEllipse(mist, random.Next(200, 900), random.Next(4, 156), random.Next(90, 360), random.Next(1, 7));
        }
        void Pine(Brush b, float x, float y, float h)
        {
            g.FillRectangle(b, x-h/65, y-h, h/32, h+1);
            for (int k = 0; k < 9; k++)
            {
                float tip = y-h + k*h*.085f;
                float w = (.042f + k*.016f)*h;
                g.FillPolygon(b, new PointF[] { new(x,tip), new(x-w,tip+h*.21f),
                    new(x,tip+h*.17f), new(x+w,tip+h*.20f) });
            }
        }
        void Ridge(string hex, float height, params int[] stops)
        {
            using var brush = new SolidBrush(Ink(hex));
            List<PointF> points = [new(0,301)];
            float noise = 0;
            for (int x = 0; x <= 900; x += 2)
            {
                double t = x * (stops.Length - 1) / 900d;
                int a = Math.Min(stops.Length - 2, (int)t);
                noise = noise * .85f + (float)(random.NextDouble() - .5) * 3;
                float y = (float)(stops[a] + (stops[a+1] - stops[a]) * (t-a)) + noise;
                points.Add(new(x,y));
                if (height > 0 && random.Next(3) == 0) Pine(brush,x,y+3,height*random.Next(3,11)/10);
            }
            points.Add(new(900,301));
            g.FillPolygon(brush, points.ToArray());
        }
        Ridge("AD7963", 0, 115,126,98,152,115,150,130,158,185,164,117,129,83);
        Ridge("785D57", 0, 140,151,149,164,126,150,173,163,199,176,145,174,132,120);
        Ridge("484749", 14, 176,170,152,142,186,197,229,204,180,158);
        Ridge("283238", 28, 155,180,190,166,218,238,250,231,211,191);
        using var dark = new SolidBrush(Ink("101D22"));
        using var beam = new Pen(dark, 3);
        using var wire = new Pen(dark, 1);
        // Observation post, crossed braces and antenna rigging.
        g.DrawLine(beam,724,160,715,249);
        g.DrawLine(beam,764,160,773,249);
        for (int k = 0; k < 2; ++k)
        {
            int y = 169 + k*34;
            g.DrawLine(beam,724-k*4,y,768+k*4,y+34);
            g.DrawLine(beam,764+k*4,y,720-k*4,y+34);
        }
        g.FillRectangle(dark,705,160,79,6);
        g.FillRectangle(dark,719,135,50,25);
        using var glass = new SolidBrush(Ink("DE9261"));
        for (int x = 722; x < 766; x += 11) g.FillRectangle(glass,x,138,9,8);
        g.FillPolygon(dark, new Point[] { new(711,135),new(739,124),new(750,124),new(777,135) });
        g.DrawLine(beam,745,131,745,69);
        g.DrawLine(wire,745,77,718,131);
        g.DrawLine(wire,745,77,770,131);
        g.DrawLine(wire,759,131,759,91);
        for (int y = 81; y < 101; y += 6) g.DrawLine(wire,739,y,751,y);
        g.DrawLine(wire,705,150,784,150);
        for (int x = 706; x <= 784; x += 11) g.DrawLine(wire,x,150,x,161);
        g.DrawBezier(wire,779,161,815,184,846,177,906,124);
        g.DrawBezier(wire,779,165,815,191,846,180,906,126);
        g.DrawBezier(wire,706,160,645,215,584,226,491,203);
        g.FillEllipse(Brushes.OrangeRed,743,66,4,4);
        Ridge("101D22", 26, 205,226,200,204,234,287,265,237,216,223);
        foreach (var (x,h) in new[] { (811,66), (841,115), (880,158), (901,179), (524,49), (471,75), (400,104) })
            Pine(dark,x,252,h);
        using var shade = new LinearGradientBrush(new Point(0,0), new Point(640,0), Ink("10191E"), Color.Transparent);
        shade.InterpolationColors = new ColorBlend
        {
            Positions = [0, .42f, 1], Colors = [Ink("10191E"), Color.FromArgb(220,Ink("10191E")), Color.FromArgb(0,Ink("10191E"))]
        };
        g.FillRectangle(shade,0,0,639,300);
        using var fade = new LinearGradientBrush(new Point(0,225),new Point(0,300),Color.FromArgb(0,Ink("10191E")),Ink("10191E"));
        g.FillRectangle(fade,0,225,900,75);
        using var accent = new SolidBrush(Ink("FFAC61"));
        using var title = new Font("Impact",83,FontStyle.Regular,GraphicsUnit.Pixel);
        using var sub = new Font("Consolas",14,FontStyle.Bold,GraphicsUnit.Pixel);
        for (int x = 44; x < 74; x+=10)
            g.FillPolygon(accent, new Point[] {new(x,54),new(x+5,40),new(x+11,40),new(x+6,54)});
        g.DrawString("F I R S T   L I G H T",sub,accent,87,38);
        g.DrawString("BROKEN",title,Brushes.WhiteSmoke,36,63);
        g.DrawString("HORIZON",title,Brushes.WhiteSmoke,36,141);
        return art;
    }
}
