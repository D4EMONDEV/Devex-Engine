namespace Devex;

/// <summary>
/// The settings of the project by their paths, as Project Settings shows them: those of the engine, such as
/// "display/window/size/mode", and those the project adds, such as "game/difficulty". On a platform, a setting takes the
/// value the project gives it there. Each getter gives back its fallback when the project has no such setting, or one of
/// another kind: a number reads from a whole number or a boolean too, and a vector fills the parts it lacks from the fallback.
/// </summary>
public static unsafe class ProjectSettings
{
    // The kinds the engine gives, in the order of SettingKind in C++.
    private const int Bool = 0;
    private const int Integer = 1;
    private const int Number = 2;
    private const int Text = 3;
    private const int Choice = 4;
    private const int Vector2 = 5;
    private const int Vector3 = 6;
    private const int Color = 7;
    private const int Texture = 8;
    private const int Scene = 9;

    // The kind of the setting, -1 without one; its numbers, and its text for the kinds that are texts.
    private static int Read(string path, double* numbers, out string? text)
    {
        using var name = new Utf8Buffer(path);
        byte* written = null;
        int kind = Bootstrap.Native.ProjectSetting(name.Pointer, numbers, &written);
        text = kind is Text or Choice or Texture or Scene ? Utf8.ToString(written) : null;
        return kind;
    }

    /// <summary>Whether the engine or the project has a setting at this path.</summary>
    public static bool Has(string path)
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out _) >= 0;
    }

    /// <summary>A setting that is on or off.</summary>
    public static bool GetBool(string path, bool fallback = false)
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out _) == Bool ? numbers[0] != 0.0 : fallback;
    }

    /// <summary>A whole number; a real number is rounded.</summary>
    public static int GetInt(string path, int fallback = 0)
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out _) is Bool or Integer or Number ? (int)Math.Round(numbers[0]) : fallback;
    }

    /// <summary>A number.</summary>
    public static float GetFloat(string path, float fallback = 0.0f)
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out _) is Bool or Integer or Number ? (float)numbers[0] : fallback;
    }

    /// <summary>A text: the word of a choice, the path of a scene, or the identifier of a texture.</summary>
    public static string GetString(string path, string fallback = "")
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out string? text) >= 0 && text != null ? text : fallback;
    }

    /// <summary>Two numbers, such as a size.</summary>
    public static Vec2 GetVec2(string path, Vec2 fallback = default)
    {
        Vec4 read = GetVec4(path, new Vec4(fallback.X, fallback.Y, 0.0f, 0.0f));
        return new Vec2(read.X, read.Y);
    }

    /// <summary>Three numbers, such as the gravity.</summary>
    public static Vec3 GetVec3(string path, Vec3 fallback = default)
    {
        Vec4 read = GetVec4(path, new Vec4(fallback.X, fallback.Y, fallback.Z, 0.0f));
        return new Vec3(read.X, read.Y, read.Z);
    }

    /// <summary>Four numbers, such as a colour: red, green, blue and alpha.</summary>
    public static Vec4 GetVec4(string path, Vec4 fallback = default)
    {
        double* numbers = stackalloc double[4];
        return Read(path, numbers, out _) switch
        {
            Vector2 => new Vec4((float)numbers[0], (float)numbers[1], fallback.Z, fallback.W),
            Vector3 => new Vec4((float)numbers[0], (float)numbers[1], (float)numbers[2], fallback.W),
            Color => new Vec4((float)numbers[0], (float)numbers[1], (float)numbers[2], (float)numbers[3]),
            _ => fallback,
        };
    }
}
