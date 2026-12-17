using Devex;

/// <summary>What C# does with the camera of a 2D game and with the points of a line.</summary>
public class CameraProbe : Component
{
    public bool IsPrimary;
    public Vec3 Pointed;
    public Vec2 Shown;
    public bool Seen;
    public bool Shaken;
    public bool ShakenWithout;
    public bool Jumped;
    public int Points;

    public override void Start()
    {
        Entity camera = Cameras.Primary;
        IsPrimary = camera.Has<Camera2D>();
        // The bottom right corner of the image, which the tests give a size of 1 by 1, then back.
        Pointed = Cameras.ScreenToWorld(new Vec2(1.0f, 1.0f));
        Seen = Cameras.WorldToScreen(Pointed, out Shown);
        Shaken = Cameras.Shake(0.75f);
        Cameras.Shake(0.75f);
        ShakenWithout = Cameras.Shake(Entity, 1.0f);
        Jumped = Cameras.Jump(camera);

        Line2D line = Entity.Get<Line2D>();
        line.Points.Clear();
        line.Points.Add(new Vec2(1.0f, 2.0f));
        line.Points.Add(new Vec2(3.0f, 4.0f));
        line.Points.Add(new Vec2(5.0f, 6.0f));
        line.Width = 0.5f;
        line.JointMode = Line2DJointMode.Round;
        Points = line.Points.Count;
    }
}
