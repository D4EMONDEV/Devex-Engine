namespace Devex;

/// <summary>
/// The camera the game is drawn from: where what it shows is in the world, and what its Camera2D component does beyond
/// following. The places are those of the last frame shown, with its smoothing, its limits and its shake.
/// </summary>
public static unsafe class Cameras
{
    /// <summary>The first camera of the scene that is Primary, which the game is drawn from; None without one.</summary>
    public static Entity Primary
    {
        get
        {
            Entity camera = default;
            Bootstrap.Native.PrimaryCamera(Scene.Current.Pointer, &camera);
            return camera;
        }
    }

    /// <summary>
    /// The point of the world under a point of the screen, such as <c>Input.MousePosition</c>, on the plane at that Z: the
    /// plane of a 2D game by default. The place of the camera when it does not look at that plane.
    /// </summary>
    public static Vec3 ScreenToWorld(Vec2 point, float z = 0.0f)
    {
        Vec3 found;
        Bootstrap.Native.ScreenToWorld(Scene.Current.Pointer, &point, z, &found);
        return found;
    }

    /// <summary>Where a point of the world shows on the screen, as <c>Input.MousePosition</c> counts; false behind the camera.</summary>
    public static bool WorldToScreen(Vec3 point, out Vec2 screen)
    {
        Vec2 found;
        int seen = Bootstrap.Native.WorldToScreen(Scene.Current.Pointer, &point, &found);
        screen = found;
        return seen != 0;
    }

    /// <summary>
    /// Shakes the camera the game is drawn from, from 0 to 1, over the shake already under way: a footstep 0.2, a hit 0.5, an
    /// explosion 1. How far and for how long is up to its Camera2D. False when it has none.
    /// </summary>
    public static bool Shake(float strength) => Shake(Primary, strength);

    /// <summary>Shakes a camera that has a Camera2D; false when it has none.</summary>
    public static bool Shake(Entity camera, float strength)
    {
        if (!camera.IsAlive || !camera.Has<Camera2D>())
        {
            return false;
        }
        Camera2D follow = camera.Get<Camera2D>();
        follow.Shake = Math.Clamp(follow.Shake + MathF.Max(strength, 0.0f), 0.0f, 1.0f);
        return true;
    }

    /// <summary>
    /// Makes a Camera2D show its target at once rather than catch up with it: after a door, or a hero brought back to the start.
    /// False when the entity has none.
    /// </summary>
    public static bool Jump(Entity camera)
    {
        if (!camera.IsAlive || !camera.Has<Camera2D>())
        {
            return false;
        }
        Camera2D follow = camera.Get<Camera2D>();
        follow.Settled = false;
        return true;
    }
}
