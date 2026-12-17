using System.Runtime.InteropServices;

namespace Devex;

/// <summary>The game as a whole: quitting it and changing its scene.</summary>
public static unsafe class Game
{
    /// <summary>Ends the game: the player quits, and the editor stops playing.</summary>
    public static void Quit() => Bootstrap.Native.RequestQuit();

    /// <summary>Replaces the scene once the updates of the frame are done; the new scene starts over.</summary>
    public static void LoadScene(AssetId scene)
    {
        Uuid uuid = scene.Uuid;
        Bootstrap.Native.LoadScene(&uuid);
    }

    /// <summary>Replaces the scene by its path, such as "res://assets/scenes/arena.dvxscene".</summary>
    public static void LoadScene(string path) => LoadScene(Assets.Find(path) ?? throw new ArgumentException($"no scene at {path}"));

    /// <summary>
    /// Loads a scene in the background: what it shows loads while this scene goes on, then it replaces
    /// this one. <see cref="LoadingProgress"/> says how far it is, for a loading screen.
    /// </summary>
    public static void LoadSceneInBackground(AssetId scene)
    {
        Uuid uuid = scene.Uuid;
        Bootstrap.Native.LoadSceneInBackground(&uuid);
    }

    /// <summary>Loads a scene in the background by its path.</summary>
    public static void LoadSceneInBackground(string path) =>
        LoadSceneInBackground(Assets.Find(path) ?? throw new ArgumentException($"no scene at {path}"));

    /// <summary>Whether a scene is loading in the background.</summary>
    public static bool IsLoadingScene => Bootstrap.Native.SceneLoadingProgress() >= 0.0f;

    /// <summary>How much of the scene loading in the background is ready, from 0 to 1; 0 when none is.</summary>
    public static float LoadingProgress => MathF.Max(Bootstrap.Native.SceneLoadingProgress(), 0.0f);
}

/// <summary>Named scenes that stay alive across level changes.</summary>
public static unsafe class Globals
{
    /// <summary>The root entity of an enabled autoload, or Entity.None.</summary>
    public static Entity Find(string name)
    {
        using var text = new Utf8Buffer(name);
        return Bootstrap.Native.FindGlobal(Scene.Current.Pointer, text.Pointer);
    }
}

/// <summary>Time of the game.</summary>
public static class Time
{
    /// <summary>Seconds since the previous frame during Update, the fixed step during FixedUpdate.</summary>
    public static float Delta { get; internal set; }

    /// <summary>Seconds of game time since the scene started.</summary>
    public static double Elapsed { get; internal set; }

    /// <summary>Frames since the scene started.</summary>
    public static long Frame { get; internal set; }

    /// <summary>
    /// How fast the game runs: 1 normally, in between for slow motion, 0 to hold it for a pause menu. The interface
    /// keeps answering, and Update still runs, with a Delta of 0. It stays through scene changes.
    /// </summary>
    public static unsafe float Scale
    {
        get => Bootstrap.Native.TimeScale();
        set => Bootstrap.Native.SetTimeScale(value);
    }
}

/// <summary>The window the game draws in.</summary>
public static unsafe class Screen
{
    /// <summary>How many frames the game draws per second, whatever <see cref="Time.Scale"/>, averaged over the last moments.</summary>
    public static float FrameRate => Bootstrap.Native.FrameRate();

    /// <summary>What the display leaves to windows, without the task bars and the like, in pixels: the sizes it makes sense to offer.</summary>
    public static Vec2 UsableSize
    {
        get
        {
            float* values = stackalloc float[2];
            Bootstrap.Native.WindowUsableSize(values);
            return new Vec2(values[0], values[1]);
        }
    }

    /// <summary>
    /// Its size in pixels, or that of the game in its own units when its project stretches it to the window
    /// (display/window/stretch/mode), as Godot gives the size of its viewport.
    /// </summary>
    public static Vec2 Size
    {
        get
        {
            float* values = stackalloc float[2];
            Bootstrap.Native.WindowSize(values);
            return new Vec2(values[0], values[1]);
        }
    }

    /// <summary>
    /// Resizes the window, in the coordinates of the window (which differ from pixels on a display
    /// scaled by the system), first putting it back to its normal state.
    /// </summary>
    public static void SetSize(int width, int height) => Bootstrap.Native.SetWindowSize(width, height);

    /// <summary>The words in the title bar of the window.</summary>
    public static void SetTitle(string title)
    {
        using var text = new Utf8Buffer(title);
        Bootstrap.Native.SetWindowTitle(text.Pointer);
    }

    /// <summary>
    /// Borderless over the whole display. PlayerSettings.Fullscreen does the same and keeps the choice
    /// of the player for the next time the game starts.
    /// </summary>
    public static bool Fullscreen
    {
        get => (Bootstrap.Native.WindowState() & 1) != 0;
        set => Bootstrap.Native.SetWindowFullscreen(value ? 1 : 0);
    }

    public static bool IsMaximized => (Bootstrap.Native.WindowState() & 2) != 0;

    public static bool IsMinimized => (Bootstrap.Native.WindowState() & 4) != 0;

    /// <summary>The scale the system gives the display of the window: 1.5 at 150 %.</summary>
    public static float DisplayScale => Bootstrap.Native.WindowDisplayScale();

    public static void Maximize() => Bootstrap.Native.MaximizeWindow();

    /// <summary>Leaves the maximized or minimized state.</summary>
    public static void Restore() => Bootstrap.Native.RestoreWindow();

    /// <summary>Centers the window on its display.</summary>
    public static void Center() => Bootstrap.Native.CenterWindow();
}

/// <summary>The assets of the game, which fields refer to by AssetId.</summary>
public static unsafe class Assets
{
    /// <summary>
    /// The asset of a source file, such as "res://assets/prefabs/crate.dvxscene"; null when there is none.
    /// An exported game only has the assets its scenes need and those of the folders the project always
    /// exports: assets found by path belong in those folders, or in a field of a component.
    /// </summary>
    public static AssetId? Find(string path)
    {
        Uuid uuid;
        using var text = new Utf8Buffer(path);
        return Bootstrap.Native.FindAsset(text.Pointer, &uuid) != 0 ? new AssetId(uuid) : null;
    }

    /// <summary>
    /// Starts loading an asset without using it, so that it is ready when it is shown: meshes, textures
    /// and materials load in the background.
    /// </summary>
    public static void Preload(AssetId asset)
    {
        Uuid uuid = asset.Uuid;
        Bootstrap.Native.PreloadAsset(&uuid);
    }

    /// <summary>Whether the asset is loaded and, for what is drawn, on the GPU.</summary>
    public static bool IsReady(AssetId asset)
    {
        Uuid uuid = asset.Uuid;
        return Bootstrap.Native.IsAssetReady(&uuid) != 0;
    }

    /// <summary>The name of the asset, as FileSystem shows it; null for an asset the game does not have.</summary>
    public static string? NameOf(AssetId asset)
    {
        Uuid uuid = asset.Uuid;
        return Utf8.ToString(Bootstrap.Native.AssetName(&uuid));
    }

    /// <summary>The type of the asset: "mesh", "texture", "material", "scene", "audio"...; null for none.</summary>
    public static string? TypeOf(AssetId asset)
    {
        Uuid uuid = asset.Uuid;
        return Utf8.ToString(Bootstrap.Native.AssetTypeName(&uuid));
    }
}

/// <summary>The curves drawn by hand in the editor, read as tweens read them.</summary>
public static unsafe class Curves
{
    /// <summary>The value of the curve at a time; 0 for a curve that cannot be loaded.</summary>
    public static float Evaluate(AssetId curve, float time)
    {
        Uuid uuid = curve.Uuid;
        float value;
        Bootstrap.Native.CurveValue(&uuid, time, &value);
        return value;
    }
}

/// <summary>A vertex of a mesh, as the engine holds it.</summary>
[StructLayout(LayoutKind.Sequential)]
public struct MeshVertex
{
    public Vec3 Position;
    public Vec3 Normal;
    /// <summary>Texture coordinates, with the origin at the top-left corner.</summary>
    public Vec2 Uv;
    /// <summary>The direction of increasing U; W is the sign of the bitangent.</summary>
    public Vec4 Tangent;
}

/// <summary>The triangles of meshes, read as mesh colliders and the navigation read them.</summary>
public static unsafe class Meshes
{
    /// <summary>The vertices of a mesh, copied; empty when it cannot be loaded.</summary>
    public static MeshVertex[] Vertices(AssetId mesh)
    {
        Uuid uuid = mesh.Uuid;
        MeshVertex* vertices;
        uint* indices;
        int vertexCount;
        int indexCount;
        return Bootstrap.Native.MeshData(&uuid, &vertices, &vertexCount, &indices, &indexCount) != 0 && vertexCount > 0
            ? new ReadOnlySpan<MeshVertex>(vertices, vertexCount).ToArray()
            : [];
    }

    /// <summary>The indices of its triangles, three by three, copied.</summary>
    public static uint[] Indices(AssetId mesh)
    {
        Uuid uuid = mesh.Uuid;
        MeshVertex* vertices;
        uint* indices;
        int vertexCount;
        int indexCount;
        return Bootstrap.Native.MeshData(&uuid, &vertices, &vertexCount, &indices, &indexCount) != 0 && indexCount > 0
            ? new ReadOnlySpan<uint>(indices, indexCount).ToArray()
            : [];
    }

    /// <summary>The box around its vertices, in the space of the mesh; false when it cannot be loaded.</summary>
    public static bool Bounds(AssetId mesh, out Vec3 min, out Vec3 max)
    {
        Uuid uuid = mesh.Uuid;
        MeshVertex* vertices;
        uint* indices;
        int vertexCount;
        int indexCount;
        min = default;
        max = default;
        if (Bootstrap.Native.MeshData(&uuid, &vertices, &vertexCount, &indices, &indexCount) == 0 || vertexCount == 0)
        {
            return false;
        }
        min = max = vertices[0].Position;
        for (int index = 1; index < vertexCount; ++index)
        {
            Vec3 position = vertices[index].Position;
            min = new Vec3(Math.Min(min.X, position.X), Math.Min(min.Y, position.Y), Math.Min(min.Z, position.Z));
            max = new Vec3(Math.Max(max.X, position.X), Math.Max(max.Y, position.Y), Math.Max(max.Z, position.Z));
        }
        return true;
    }
}

/// <summary>The images of the game.</summary>
public static unsafe class Textures
{
    /// <summary>Its width and height in pixels, once it is loaded; zero before.</summary>
    public static Vec2 Size(AssetId texture)
    {
        Uuid uuid = texture.Uuid;
        int* size = stackalloc int[2];
        Bootstrap.Native.TextureSize(&uuid, size);
        return new Vec2(size[0], size[1]);
    }
}

/// <summary>The sprites cut from textures.</summary>
public static unsafe class Sprites
{
    /// <summary>Its width and height in meters, as it is drawn; zero for a sprite that cannot be loaded.</summary>
    public static Vec2 Size(AssetId sprite)
    {
        Uuid uuid = sprite.Uuid;
        float* values = stackalloc float[4];
        Bootstrap.Native.SpriteSize(&uuid, values);
        return new Vec2(values[0], values[1]);
    }

    /// <summary>The point it stands on, from (0, 0) at its bottom-left corner to (1, 1) at its top-right one.</summary>
    public static Vec2 Pivot(AssetId sprite)
    {
        Uuid uuid = sprite.Uuid;
        float* values = stackalloc float[4];
        Bootstrap.Native.SpriteSize(&uuid, values);
        return new Vec2(values[2], values[3]);
    }
}

/// <summary>Where a ray met the ground of a terrain.</summary>
[StructLayout(LayoutKind.Sequential)]
public struct TerrainHit
{
    public Vec3 Point;
    public Vec3 Normal;
    public float Distance;
}

/// <summary>
/// The ground of the terrains of the scene: its height under a point, which way it faces, its holes,
/// and where a ray meets it. Without a terrain entity, every terrain of the scene is looked at.
/// </summary>
public static unsafe class Terrains
{
    /// <summary>The height in the world of the ground above or below a point; false outside it, or over a hole.</summary>
    public static bool HeightAt(Vec3 point, out float height, Entity terrain = default)
    {
        float found;
        bool hit = Bootstrap.Native.TerrainHeight(Scene.Current.Pointer, terrain, &point, &found) != 0;
        height = found;
        return hit;
    }

    /// <summary>Which way the ground faces there.</summary>
    public static bool NormalAt(Vec3 point, out Vec3 normal, Entity terrain = default)
    {
        Vec3 found;
        bool hit = Bootstrap.Native.TerrainNormal(Scene.Current.Pointer, terrain, &point, &found) != 0;
        normal = found;
        return hit;
    }

    /// <summary>Whether the ground has a hole there, which nothing stands on.</summary>
    public static bool IsHole(Vec3 point, Entity terrain = default) =>
        Bootstrap.Native.TerrainHole(Scene.Current.Pointer, terrain, &point) != 0;

    /// <summary>Where a ray first meets the ground within the distance, passing through its holes.</summary>
    public static bool Raycast(Vec3 origin, Vec3 direction, float maxDistance, out TerrainHit hit, Entity terrain = default)
    {
        TerrainHit found;
        bool met = Bootstrap.Native.TerrainRaycast(Scene.Current.Pointer, terrain, &origin, &direction, maxDistance, &found) != 0;
        hit = met ? found : default;
        return met;
    }
}

/// <summary>Prefabs placed by the game while it plays.</summary>
public static unsafe class Prefabs
{
    /// <summary>A new instance of the prefab, under a parent or at the root; None when it cannot be loaded.</summary>
    public static Entity Instantiate(AssetId prefab, Entity parent = default)
    {
        Uuid uuid = prefab.Uuid;
        return Bootstrap.Native.InstantiatePrefab(Scene.Current.Pointer, &uuid, parent);
    }

    /// <summary>A new instance of the prefab, placed at a position of its parent (of the world at the root).</summary>
    public static Entity Instantiate(AssetId prefab, Vec3 position, Entity parent = default)
    {
        Entity instance = Instantiate(prefab, parent);
        if (instance.IsValid && instance.HasTransform)
        {
            instance.Transform.Position = position;
        }
        return instance;
    }
}

/// <summary>What a ray or a moving sphere hit.</summary>
[StructLayout(LayoutKind.Sequential)]
public struct RayHit
{
    /// <summary>The entity of the body hit: the entity of its RigidBody, or of its collider.</summary>
    public Entity Entity;
    public Vec3 Point;
    public Vec3 Normal;
    public float Distance;
}

/// <summary>Whether two bodies started or stopped touching.</summary>
public enum ContactPhase : byte
{
    Begin = 0,
    End = 1,
}

/// <summary>Two bodies that started or stopped touching during the frame.</summary>
[StructLayout(LayoutKind.Explicit, Size = 24)]
public readonly struct Contact
{
    [FieldOffset(0)] public readonly ContactPhase Phase;
    [FieldOffset(4)] public readonly Entity First;
    [FieldOffset(12)] public readonly Entity Second;
    /// <summary>At least one of the bodies is a trigger: nothing was blocked, something entered or left.</summary>
    [FieldOffset(20)] public readonly bool Trigger;

    public bool Involves(Entity entity) => First == entity || Second == entity;

    /// <summary>The entity touching the given one.</summary>
    public Entity Other(Entity entity) => First == entity ? Second : First;
}

/// <summary>A joint that broke during the frame, and the bodies it tied; BodyB is not valid for the world.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly struct JointBreak
{
    public readonly Entity Joint;
    public readonly Entity BodyA;
    public readonly Entity BodyB;
}

/// <summary>The simulation of the scene: queries, forces, and the contacts of the frame.</summary>
public static unsafe class Physics
{
    /// <summary>A mask of every collision layer.</summary>
    public const uint AllLayers = 0xFFFF;

    /// <summary>The closest body along a ray, among the layers of the mask, ignoring the bodies of an entity.</summary>
    public static bool Raycast(Vec3 origin, Vec3 direction, float maxDistance, out RayHit hit, uint layers = AllLayers,
                               Entity ignore = default)
    {
        RayHit result;
        bool found = Bootstrap.Native.Raycast(&origin, &direction, maxDistance, layers, ignore, &result) != 0;
        hit = found ? result : default;
        return found;
    }

    /// <summary>The first body a sphere moving along the direction touches.</summary>
    public static bool SphereCast(Vec3 origin, float radius, Vec3 direction, float maxDistance, out RayHit hit,
                                  uint layers = AllLayers, Entity ignore = default)
    {
        RayHit result;
        bool found = Bootstrap.Native.SphereCast(&origin, radius, &direction, maxDistance, layers, ignore, &result) != 0;
        hit = found ? result : default;
        return found;
    }

    /// <summary>
    /// The closest solid body along a ray, passing through triggers, as particles bounce off what they meet.
    /// </summary>
    public static bool RaycastSolid(Vec3 origin, Vec3 direction, float maxDistance, out RayHit hit, uint layers = AllLayers)
    {
        RayHit result;
        bool found = Bootstrap.Native.RaycastSolid(&origin, &direction, maxDistance, layers, &result) != 0;
        hit = found ? result : default;
        return found;
    }

    /// <summary>The entities whose bodies intersect a sphere, each once.</summary>
    public static Entity[] OverlapSphere(Vec3 center, float radius, uint layers = AllLayers, Entity ignore = default)
    {
        Entity* entities;
        int count = Bootstrap.Native.OverlapSphere(&center, radius, layers, ignore, &entities);
        return count == 0 ? [] : new ReadOnlySpan<Entity>(entities, count).ToArray();
    }

    /// <summary>A force on the dynamic body of the entity during the next step, in world space.</summary>
    public static void AddForce(Entity entity, Vec3 force) => Bootstrap.Native.AddForce(entity, &force);

    public static void AddTorque(Entity entity, Vec3 torque) => Bootstrap.Native.AddTorque(entity, &torque);

    /// <summary>Changes the velocity of the dynamic body of the entity at once.</summary>
    public static void AddImpulse(Entity entity, Vec3 impulse) => Bootstrap.Native.AddImpulse(entity, &impulse);

    public static void AddImpulseAt(Entity entity, Vec3 impulse, Vec3 point)
        => Bootstrap.Native.AddImpulseAt(entity, &impulse, &point);

    /// <summary>
    /// The contacts that began or ended during the physics steps of the frame, seen during Update: those
    /// of 3D bodies, then those of 2D bodies.
    /// </summary>
    public static ReadOnlySpan<Contact> Contacts
    {
        get
        {
            Contact* contacts;
            int count = Bootstrap.Native.Contacts(&contacts);
            return count == 0 ? [] : new ReadOnlySpan<Contact>(contacts, count);
        }
    }

    /// <summary>
    /// The joints, of 3D and 2D physics, that broke past their force or torque during the physics steps
    /// of the frame, seen during Update. A broken joint stays broken until its component changes.
    /// </summary>
    public static ReadOnlySpan<JointBreak> BrokenJoints
    {
        get
        {
            JointBreak* joints;
            int count = Bootstrap.Native.BrokenJoints(&joints);
            return count == 0 ? [] : new ReadOnlySpan<JointBreak>(joints, count);
        }
    }
}

/// <summary>
/// The navigation of the scene: NavMeshAgent components walk the navigation mesh of its
/// NavMeshSurface to the destinations given here, and paths along it are found on demand.
/// </summary>
public static unsafe class Navigation
{
    /// <summary>
    /// Sends an agent to the point of the navigation mesh closest to a destination; false when the
    /// destination is far from the mesh.
    /// </summary>
    public static bool SetDestination(Entity agent, Vec3 destination) => Bootstrap.Native.NavSetDestination(agent, &destination) != 0;

    /// <summary>Stops the agent where it is.</summary>
    public static void Stop(Entity agent) => Bootstrap.Native.NavStop(agent);

    /// <summary>Whether the agent walks to a destination; false once it arrived.</summary>
    public static bool HasDestination(Entity agent) => Bootstrap.Native.NavHasDestination(agent) != 0;

    /// <summary>How far the agent still has to walk along its path.</summary>
    public static float RemainingDistance(Entity agent) => Bootstrap.Native.NavRemainingDistance(agent);

    /// <summary>The corners of the shortest path along the navigation mesh; empty when there is none.</summary>
    public static Vec3[] FindPath(Vec3 from, Vec3 to)
    {
        Vec3* corners;
        int count = Bootstrap.Native.NavFindPath(&from, &to, &corners);
        return count == 0 ? [] : new ReadOnlySpan<Vec3>(corners, count).ToArray();
    }

    /// <summary>The point of the navigation mesh closest to a point, within a distance.</summary>
    public static bool SamplePosition(Vec3 point, float maxDistance, out Vec3 position)
    {
        Vec3 found;
        bool hit = Bootstrap.Native.NavSamplePosition(&point, maxDistance, &found) != 0;
        position = found;
        return hit;
    }

    /// <summary>Walks a straight line along the navigation mesh; true when it leaves the mesh, at the position given.</summary>
    public static bool Raycast(Vec3 from, Vec3 to, out Vec3 position, out Vec3 normal)
    {
        Vec3 hit;
        Vec3 away;
        bool blocked = Bootstrap.Native.NavRaycast(&from, &to, &hit, &away) != 0;
        position = hit;
        normal = away;
        return blocked;
    }
}

/// <summary>What a 2D ray hit.</summary>
[StructLayout(LayoutKind.Sequential)]
public struct RayHit2D
{
    /// <summary>The entity of the body hit: the entity of its RigidBody2D, or of its collider.</summary>
    public Entity Entity;
    public Vec2 Point;
    public Vec2 Normal;
    public float Distance;
}

/// <summary>
/// The 2D simulation of the scene, in the XY plane: queries and forces. Its contacts come with the
/// others in <see cref="Physics.Contacts"/>, and reach OnCollisionEnter and OnTriggerEnter alike.
/// </summary>
public static unsafe class Physics2D
{
    /// <summary>
    /// The closest 2D body along a ray, among the layers of the mask, through triggers, ignoring the
    /// bodies of an entity.
    /// </summary>
    public static bool Raycast(Vec2 origin, Vec2 direction, float maxDistance, out RayHit2D hit,
                               uint layers = Physics.AllLayers, Entity ignore = default)
    {
        RayHit2D result;
        bool found = Bootstrap.Native.Raycast2D(&origin, &direction, maxDistance, layers, ignore, &result) != 0;
        hit = found ? result : default;
        return found;
    }

    /// <summary>The entities whose 2D bodies, triggers included, overlap a circle, each once.</summary>
    public static Entity[] OverlapCircle(Vec2 center, float radius, uint layers = Physics.AllLayers, Entity ignore = default)
    {
        Entity* entities;
        int count = Bootstrap.Native.OverlapCircle2D(&center, radius, layers, ignore, &entities);
        return count == 0 ? [] : new ReadOnlySpan<Entity>(entities, count).ToArray();
    }

    /// <summary>A force on the dynamic 2D body of the entity during the next step.</summary>
    public static void AddForce(Entity entity, Vec2 force) => Bootstrap.Native.AddForce2D(entity, &force);

    /// <summary>A torque around Z on the dynamic 2D body of the entity during the next step.</summary>
    public static void AddTorque(Entity entity, float torque) => Bootstrap.Native.AddTorque2D(entity, torque);

    /// <summary>Changes the velocity of the dynamic 2D body of the entity at once.</summary>
    public static void AddImpulse(Entity entity, Vec2 impulse) => Bootstrap.Native.AddImpulse2D(entity, &impulse);
}

/// <summary>
/// The sounds of the game: those of the AudioSource components of entities, sounds played once, and
/// the volumes of the audio groups of the project.
/// </summary>
public static unsafe class Audio
{
    /// <summary>The name of the volume of every group together.</summary>
    public const string Master = "Master";

    /// <summary>Plays the clip of the AudioSource of the entity from its start.</summary>
    public static void Play(Entity entity) => Bootstrap.Native.PlaySound(Scene.Current.Pointer, entity);

    public static void Stop(Entity entity) => Bootstrap.Native.StopSound(entity);

    public static void Pause(Entity entity) => Bootstrap.Native.PauseSound(entity);

    /// <summary>Goes on from where Pause stopped.</summary>
    public static void Resume(Entity entity) => Bootstrap.Native.ResumeSound(entity);

    public static bool IsPlaying(Entity entity) => Bootstrap.Native.IsSoundPlaying(entity) != 0;

    /// <summary>The length of a clip in seconds; 0 for a clip that cannot be loaded.</summary>
    public static double ClipLength(AssetId clip)
    {
        Uuid uuid = clip.Uuid;
        return Bootstrap.Native.AudioClipLength(&uuid);
    }

    /// <summary>Plays a clip once at a position of the world, in an audio group.</summary>
    public static void PlayOneShot(AssetId clip, Vec3 position, float volume = 1.0f, uint group = 0)
    {
        Uuid uuid = clip.Uuid;
        Bootstrap.Native.PlayOneShot(&uuid, &position, volume, group, 1);
    }

    /// <summary>Plays a clip once, everywhere at the same volume, as music or the sounds of an interface.</summary>
    public static void PlayOneShot(AssetId clip, float volume = 1.0f, uint group = 0)
    {
        Uuid uuid = clip.Uuid;
        Vec3 position = default;
        Bootstrap.Native.PlayOneShot(&uuid, &position, volume, group, 0);
    }

    /// <summary>The volume of an audio group of the project, or of all of them with <see cref="Master"/>.</summary>
    public static float GetGroupVolume(string group)
    {
        using var text = new Utf8Buffer(group);
        float volume = Bootstrap.Native.GroupVolume(text.Pointer);
        return volume >= 0.0f ? volume : throw new ArgumentException($"no audio group {group}");
    }

    /// <summary>
    /// Changes the volume of an audio group until the game ends, as a settings menu does: 1 leaves the
    /// sounds as they are, 0 silences them.
    /// </summary>
    public static void SetGroupVolume(string group, float volume)
    {
        using var text = new Utf8Buffer(group);
        if (Bootstrap.Native.SetGroupVolume(text.Pointer, volume) == 0)
        {
            throw new ArgumentException($"no audio group {group}");
        }
    }

    /// <summary>Whether an audio bus of the project is silenced, as Godot's AudioServer.IsBusMute.</summary>
    public static bool IsBusMuted(string bus)
    {
        using var text = new Utf8Buffer(bus);
        int muted = Bootstrap.Native.BusMute(text.Pointer);
        return muted >= 0 ? muted != 0 : throw new ArgumentException($"no audio bus {bus}");
    }

    /// <summary>Silences an audio bus, and what sends its sounds to it, or lets it be heard again, until the game ends.</summary>
    public static void SetBusMuted(string bus, bool muted)
    {
        using var text = new Utf8Buffer(bus);
        if (Bootstrap.Native.SetBusMute(text.Pointer, muted ? 1 : 0) == 0)
        {
            throw new ArgumentException($"no audio bus {bus} that can be muted");
        }
    }

    /// <summary>Whether an effect of an audio bus, or of <see cref="Master"/>, by its place in the chain, changes the sounds.</summary>
    public static bool IsBusEffectEnabled(string bus, int effect)
    {
        using var text = new Utf8Buffer(bus);
        int enabled = Bootstrap.Native.BusEffectEnabled(text.Pointer, effect);
        return enabled >= 0 ? enabled != 0 : throw new ArgumentException($"no effect {effect} on the audio bus {bus}");
    }

    /// <summary>
    /// Turns an effect of an audio bus on or off until the game ends, as a muffled sound under water: off, the sounds go
    /// through it as they are.
    /// </summary>
    public static void SetBusEffectEnabled(string bus, int effect, bool enabled)
    {
        using var text = new Utf8Buffer(bus);
        if (Bootstrap.Native.SetBusEffectEnabled(text.Pointer, effect, enabled ? 1 : 0) == 0)
        {
            throw new ArgumentException($"no effect {effect} on the audio bus {bus}");
        }
    }
}

/// <summary>
/// The uniforms of the materials drawn by shaders of the project, changed while the game runs, as
/// Godot's set_shader_parameter: every object drawn with the material changes. Its file keeps its
/// values, which come back when the editor stops playing. Instance uniforms are given by each object,
/// with <see cref="InstanceShaderParameters"/>.
/// </summary>
public static unsafe class Materials
{
    public static void SetShaderParameter(AssetId material, string name, float value) => Set(material, name, new Vec4(value, 0.0f, 0.0f, 0.0f));

    public static void SetShaderParameter(AssetId material, string name, Vec2 value) => Set(material, name, new Vec4(value.X, value.Y, 0.0f, 0.0f));

    public static void SetShaderParameter(AssetId material, string name, Vec3 value) =>
        Set(material, name, new Vec4(value.X, value.Y, value.Z, 0.0f));

    public static void SetShaderParameter(AssetId material, string name, Vec4 value) => Set(material, name, value);

    public static void SetShaderParameter(AssetId material, string name, int value) => Set(material, name, new Vec4(value, 0.0f, 0.0f, 0.0f));

    public static void SetShaderParameter(AssetId material, string name, bool value) => Set(material, name, new Vec4(value ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f));

    /// <summary>Gives a texture uniform of the material another texture of the project.</summary>
    public static void SetShaderParameter(AssetId material, string name, AssetId texture)
    {
        Uuid uuid = material.Uuid;
        Uuid textureUuid = texture.Uuid;
        using var text = new Utf8Buffer(name);
        byte* error = null;
        if (Bootstrap.Native.SetShaderTexture(&uuid, text.Pointer, &textureUuid, &error) == 0)
        {
            throw new ArgumentException(Utf8.ToString(error));
        }
    }

    /// <summary>
    /// The value of a uniform of the material, in as many components as it has: the one it was given,
    /// else the default of its shader.
    /// </summary>
    public static Vec4 GetShaderParameter(AssetId material, string name)
    {
        Uuid uuid = material.Uuid;
        using var text = new Utf8Buffer(name);
        Vec4 value;
        return Bootstrap.Native.ShaderParameter(&uuid, text.Pointer, &value) != 0
            ? value
            : throw new ArgumentException($"the material has no shader uniform {name}");
    }

    private static void Set(AssetId material, string name, Vec4 value)
    {
        Uuid uuid = material.Uuid;
        using var text = new Utf8Buffer(name);
        byte* error = null;
        if (Bootstrap.Native.SetShaderParameter(&uuid, text.Pointer, &value, &error) == 0)
        {
            throw new ArgumentException(Utf8.ToString(error));
        }
    }
}

/// <summary>
/// The instance uniforms of the shader an object draws with, as Godot's set_instance_shader_parameter:
/// its renderer (MeshRenderer, SkinnedMeshRenderer, SpriteRenderer, Tilemap) gives them its own values,
/// the flash of one enemy that was hit, and the objects that give none keep the defaults of the
/// shader. Tweens reach them as "SpriteRenderer.instance_shader_parameters/flash".
/// </summary>
public static unsafe class InstanceShaderParameters
{
    public static void SetInstanceShaderParameter(this Entity entity, string name, float value) =>
        Set(entity, name, new Vec4(value, 0.0f, 0.0f, 0.0f));

    public static void SetInstanceShaderParameter(this Entity entity, string name, Vec2 value) =>
        Set(entity, name, new Vec4(value.X, value.Y, 0.0f, 0.0f));

    public static void SetInstanceShaderParameter(this Entity entity, string name, Vec3 value) =>
        Set(entity, name, new Vec4(value.X, value.Y, value.Z, 0.0f));

    public static void SetInstanceShaderParameter(this Entity entity, string name, Vec4 value) => Set(entity, name, value);

    public static void SetInstanceShaderParameter(this Entity entity, string name, int value) =>
        Set(entity, name, new Vec4(value, 0.0f, 0.0f, 0.0f));

    public static void SetInstanceShaderParameter(this Entity entity, string name, bool value) =>
        Set(entity, name, new Vec4(value ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f));

    /// <summary>The value the object gives the uniform, else the default of its shader.</summary>
    public static Vec4 GetInstanceShaderParameter(this Entity entity, string name)
    {
        using var text = new Utf8Buffer(name);
        Vec4 value;
        return Bootstrap.Native.InstanceShaderParameter(Scene.Current.Pointer, entity, text.Pointer, &value) != 0
            ? value
            : throw new ArgumentException($"'{entity.Name}' draws with no instance uniform {name}");
    }

    /// <summary>Lets the object take the default of the shader again.</summary>
    public static void ResetInstanceShaderParameter(this Entity entity, string name)
    {
        using var text = new Utf8Buffer(name);
        Bootstrap.Native.ResetInstanceShaderParameter(Scene.Current.Pointer, entity, text.Pointer);
    }

    private static void Set(Entity entity, string name, Vec4 value)
    {
        using var text = new Utf8Buffer(name);
        if (Bootstrap.Native.SetInstanceShaderParameter(Scene.Current.Pointer, entity, text.Pointer, &value) == 0)
        {
            throw new InvalidOperationException($"'{entity.Name}' has no renderer to give {name} to");
        }
    }
}

/// <summary>
/// The blend shapes of the mesh an object shows, the morph targets of its model: a smile, a closed eye. 0 is the mesh as it
/// was made, 1 the whole shape. The clips of the model move them, as do the tracks of an AnimationPlayer and tweens, by
/// "SkinnedMeshRenderer.blend_shapes/smile".
/// </summary>
public static class BlendShapes
{
    /// <summary>Shows as much of a shape of the mesh of the entity.</summary>
    public static void SetBlendShape(this Entity entity, string name, float weight)
    {
        bool shown = false;
        if (entity.TryGet(out SkinnedMeshRenderer skinned))
        {
            Set(skinned.BlendShapeNames, skinned.BlendShapeWeights, name, weight);
            shown = true;
        }
        if (entity.TryGet(out MeshRenderer renderer))
        {
            Set(renderer.BlendShapeNames, renderer.BlendShapeWeights, name, weight);
            shown = true;
        }
        if (!shown)
        {
            throw new InvalidOperationException($"'{entity.Name}' has no mesh to give {name} to");
        }
    }

    /// <summary>The weight the entity gives the shape; 0 for one it gives none, which shows as its model has it.</summary>
    public static float GetBlendShape(this Entity entity, string name)
    {
        if (entity.TryGet(out SkinnedMeshRenderer skinned) && Find(skinned.BlendShapeNames, name) is >= 0 and int bone &&
            bone < skinned.BlendShapeWeights.Count)
        {
            return skinned.BlendShapeWeights[bone];
        }
        return entity.TryGet(out MeshRenderer renderer) && Find(renderer.BlendShapeNames, name) is >= 0 and int index &&
               index < renderer.BlendShapeWeights.Count
            ? renderer.BlendShapeWeights[index]
            : 0.0f;
    }

    private static int Find(NativeStringList names, string name)
    {
        for (int index = 0; index < names.Count; ++index)
        {
            if (names[index] == name)
            {
                return index;
            }
        }
        return -1;
    }

    private static void Set(NativeStringList names, NativeList<float> weights, string name, float weight)
    {
        int index = Find(names, name);
        if (index < 0)
        {
            index = names.Count;
            names.Add(name);
        }
        while (weights.Count <= index)
        {
            weights.Add(0.0f);
        }
        weights[index] = weight;
    }
}

/// <summary>
/// An event an animation played past: the entity of its Animator, SpriteAnimator or AnimationPlayer, and the name the animation gives it.
/// </summary>
public readonly record struct AnimationEvent(Entity Entity, string Name);

/// <summary>
/// The animations of the game: the clips the Animator components play on the bones of their entity.
/// </summary>
public static unsafe class Animation
{
    /// <summary>
    /// The events the animations played past this frame, in the order they came: those of the clips
    /// of Animators, set in the import settings of their model, of the frames of SpriteAnimators, set in
    /// their .dvxframes, and of the event tracks of AnimationPlayers. They also reach the
    /// OnAnimationEvent of the components of the entity.
    /// </summary>
    public static AnimationEvent[] Events
    {
        get
        {
            NativeAnimationEvent* events = null;
            int count = Bootstrap.Native.AnimationEvents(&events);
            return Read(events, count);
        }
    }

    /// <summary>
    /// The animations of AnimationPlayers that came to their end this frame, with the entity of their
    /// player. They also reach the OnAnimationFinished of its components.
    /// </summary>
    public static AnimationEvent[] Finished
    {
        get
        {
            NativeAnimationEvent* finished = null;
            int count = Bootstrap.Native.FinishedAnimations(&finished);
            return Read(finished, count);
        }
    }

    private static AnimationEvent[] Read(NativeAnimationEvent* events, int count)
    {
        var read = new AnimationEvent[count];
        for (int index = 0; index < count; ++index)
        {
            read[index] = new AnimationEvent(events[index].Entity, Utf8.ToString(events[index].Name) ?? string.Empty);
        }
        return read;
    }

    /// <summary>
    /// Plays a clip on the animator of the entity, crossfading over fade seconds; a negative fade
    /// takes the blend time of the Animator. The clip becomes the one the Animator holds.
    /// </summary>
    public static void Play(Entity entity, AssetId clip, float fade = -1.0f)
    {
        Uuid uuid = clip.Uuid;
        Bootstrap.Native.PlayAnimation(Scene.Current.Pointer, entity, &uuid, fade);
    }

    /// <summary>Plays the clip the Animator already holds, from its start.</summary>
    public static void Play(Entity entity)
    {
        if (entity.TryGet(out Animator animator))
        {
            Uuid uuid = animator.Clip.Uuid;
            Bootstrap.Native.PlayAnimation(Scene.Current.Pointer, entity, &uuid, 0.0f);
        }
    }

    public static void Stop(Entity entity) => Bootstrap.Native.StopAnimation(entity);

    public static void Pause(Entity entity) => Bootstrap.Native.PauseAnimation(entity);

    /// <summary>Goes on from where Pause stopped.</summary>
    public static void Resume(Entity entity) => Bootstrap.Native.ResumeAnimation(entity);

    public static bool IsPlaying(Entity entity) => Bootstrap.Native.IsAnimationPlaying(entity) != 0;

    /// <summary>Seconds into the clip that plays.</summary>
    public static float GetTime(Entity entity) => Bootstrap.Native.AnimationTime(entity);

    /// <summary>Jumps to a time of the clip and poses the bones there.</summary>
    public static void SetTime(Entity entity, float seconds)
        => Bootstrap.Native.SetAnimationTime(Scene.Current.Pointer, entity, seconds);

    /// <summary>Sets a float parameter of the state machine of the Animator of the entity.</summary>
    public static void SetFloat(Entity entity, string parameter, float value) => SetParameter(entity, parameter, 0, value);

    public static void SetInteger(Entity entity, string parameter, int value) => SetParameter(entity, parameter, 1, value);

    public static void SetBool(Entity entity, string parameter, bool value) => SetParameter(entity, parameter, 2, value ? 1.0f : 0.0f);

    /// <summary>Sets a trigger, which the transition it lets through resets.</summary>
    public static void SetTrigger(Entity entity, string parameter) => SetParameter(entity, parameter, 3, 1.0f);

    public static void ResetTrigger(Entity entity, string parameter) => SetParameter(entity, parameter, 4, 0.0f);

    /// <summary>A parameter of the state machine; bools and triggers read as 0 or 1.</summary>
    public static float GetFloat(Entity entity, string parameter)
    {
        using var text = new Utf8Buffer(parameter);
        float value;
        Bootstrap.Native.AnimatorParameter(entity, text.Pointer, &value);
        return value;
    }

    public static int GetInteger(Entity entity, string parameter) => (int)MathF.Round(GetFloat(entity, parameter));

    public static bool GetBool(Entity entity, string parameter) => GetFloat(entity, parameter) != 0.0f;

    /// <summary>The state the state machine of the entity is in; empty without a controller.</summary>
    public static string GetState(Entity entity) => ReadState(entity, out _);

    /// <summary>The state a layer of the state machine is in; empty without that layer.</summary>
    public static string GetState(Entity entity, string layer) => ReadLayerState(entity, layer, out _);

    /// <summary>Whether the state machine of the entity is in a state.</summary>
    public static bool IsInState(Entity entity, string state) => GetState(entity) == state;

    /// <summary>Whether a layer of the state machine of the entity is in a state.</summary>
    public static bool IsInState(Entity entity, string state, string layer) => GetState(entity, layer) == state;

    /// <summary>How far into its state the state machine is: 1 at its end, more for a state that loops.</summary>
    public static float GetStateTime(Entity entity)
    {
        ReadState(entity, out float time);
        return time;
    }

    /// <summary>How far into its state a layer of the state machine is.</summary>
    public static float GetStateTime(Entity entity, string layer)
    {
        ReadLayerState(entity, layer, out float time);
        return time;
    }

    /// <summary>
    /// Sets how much of the pose of a layer of the state machine shows, from 0 to 1, in place of the
    /// weight its controller gives it: an arm that aims only while the character holds a weapon. The
    /// weight parameter of the layer, when it names one, still multiplies it.
    /// </summary>
    public static void SetLayerWeight(Entity entity, string layer, float weight)
    {
        using var text = new Utf8Buffer(layer);
        Bootstrap.Native.SetAnimatorLayerWeight(entity, text.Pointer, weight);
    }

    /// <summary>The weight code or the controller gives a layer; 0 for a layer neither knows.</summary>
    public static float GetLayerWeight(Entity entity, string layer)
    {
        using var text = new Utf8Buffer(layer);
        float weight;
        Bootstrap.Native.AnimatorLayerWeight(entity, text.Pointer, &weight);
        return weight;
    }

    private static void SetParameter(Entity entity, string parameter, int kind, float value)
    {
        using var text = new Utf8Buffer(parameter);
        Bootstrap.Native.SetAnimatorParameter(entity, text.Pointer, kind, value);
    }

    private static string ReadState(Entity entity, out float time)
    {
        float read;
        byte* state = Bootstrap.Native.AnimatorState(entity, &read);
        time = read;
        return Utf8.ToString(state) ?? "";
    }

    private static string ReadLayerState(Entity entity, string layer, out float time)
    {
        using var text = new Utf8Buffer(layer);
        float read;
        byte* state = Bootstrap.Native.AnimatorLayerState(entity, text.Pointer, &read);
        time = read;
        return Utf8.ToString(state) ?? "";
    }
}

/// <summary>
/// Frame by frame animation of sprites: the SpriteAnimator components, which show the frames of an
/// animation of their sprite frames on the SpriteRenderer of their entity.
/// </summary>
public static class SpriteAnimations
{
    /// <summary>
    /// Plays an animation by name. Another animation starts from its first frame; the one already
    /// playing goes on, so that this can be called every frame; one that ended starts again.
    /// </summary>
    public static void Play(this SpriteAnimator animator, string animation)
    {
        if (animator.Animation != animation)
        {
            animator.Animation = animation;
        }
        else if (!animator.Playing)
        {
            // Backwards, the animation starts from its last frame, where the frame is clamped to.
            animator.Frame = animator.Speed < 0.0f ? int.MaxValue : 0;
        }
        animator.Playing = true;
    }
}

/// <summary>
/// The AnimationPlayer components, which play the animations of a .dvxanims file on the fields of the entities under them: a
/// door that opens, a menu that slides in, a cutscene.
/// </summary>
public static class AnimationPlayers
{
    /// <summary>
    /// Plays an animation by name from its start, or from its end at a negative speed, fading from where things are over
    /// fade seconds; a negative fade takes the blend time of the player. The one that plays already goes on, and one that
    /// was paused goes on from where it was, so that this can be called every frame. What waited is forgotten.
    /// </summary>
    public static void Play(this AnimationPlayer player, string animation, float fade = -1.0f, float speed = 1.0f)
    {
        // As animation::play of the engine.
        player.Queue.Clear();
        player.PlaySpeed = speed;
        if (player.Current == animation && !player.Ended)
        {
            player.Playing = true;
            return;
        }
        player.Current = animation;
        player.Fade = fade;
        player.Time = speed * player.Speed < 0.0f ? float.MaxValue : 0.0f;
        player.Playing = animation.Length > 0;
        player.Ended = !player.Playing;
        ++player.Plays;
    }

    /// <summary>Plays the animation the player holds: goes on from a pause, or starts over.</summary>
    public static void Play(this AnimationPlayer player) => player.Play(player.Current, player.Fade, player.PlaySpeed);

    /// <summary>Plays an animation from its end to its start: the door that opened closes.</summary>
    public static void PlayBackwards(this AnimationPlayer player, string animation, float fade = -1.0f) => player.Play(animation, fade, -1.0f);

    /// <summary>Plays an animation once the one that plays ends, after those that wait already; at once when none plays.</summary>
    public static void Enqueue(this AnimationPlayer player, string animation)
    {
        if (player.Playing)
        {
            player.Queue.Add(animation);
        }
        else
        {
            player.Play(animation);
        }
    }

    /// <summary>Holds the animation where it is: Play goes on from there.</summary>
    public static void Pause(this AnimationPlayer player) => player.Playing = false;

    /// <summary>Stops, leaving things where they are, and forgets what waits: Play starts over.</summary>
    public static void Stop(this AnimationPlayer player)
    {
        player.Playing = false;
        player.Ended = true;
        player.Time = 0.0f;
        player.Queue.Clear();
    }

    /// <summary>
    /// Moves the player to a time of its animation in seconds, without passing the events on the way. Things go there even
    /// when it does not play.
    /// </summary>
    public static void Seek(this AnimationPlayer player, float seconds)
    {
        player.Time = MathF.Max(seconds, 0.0f);
        player.Moved = true;
    }
}

/// <summary>What a tile is to the game, as its tileset says.</summary>
public enum TileCollision : byte
{
    /// <summary>Walked through.</summary>
    None,
    /// <summary>Solid on every side: ground, walls.</summary>
    Full,
    /// <summary>Holds up what lands on it from above, lets through what comes from below.</summary>
    Top,
    /// <summary>A custom collision outline drawn in the tileset editor.</summary>
    Polygon,
}

/// <summary>
/// The Tilemap components of the scene: grids of cells painted with the tiles of a tileset, which
/// gives them their shape. Square cell (x, y) covers [x, x + 1) by [y, y + 1) cells from the origin
/// of its entity, y up; isometric ones go up to the right along x and up to the left along y.
/// </summary>
public static unsafe class Tilemaps
{
    /// <summary>The flags of a cell that mirror its tile, above its identifier.</summary>
    public const int FlipX = 0x4000;
    public const int FlipY = 0x8000;
    /// <summary>The flag of a cell whose tile is first swapped across its diagonal, its right becoming its top.</summary>
    public const int Transposed = 0x10000;

    /// <summary>The tile of a cell with the flags that turn it, as SetCell takes it; 0 for none.</summary>
    public static int GetCell(Entity tilemap, int x, int y)
        => Bootstrap.Native.TileAt(Scene.Current.Pointer, tilemap, x, y);

    /// <summary>Paints a cell with a tile and the flags that turn it; 0 empties it.</summary>
    public static void SetCell(Entity tilemap, int x, int y, int cell)
        => Bootstrap.Native.SetTile(Scene.Current.Pointer, tilemap, x, y, cell);

    /// <summary>
    /// A cell whose tile is turned by quarters from how it is, counterclockwise: SetCell(map, x, y,
    /// Turned(tile, 1)) lays a tile on its side.
    /// </summary>
    public static int Turned(int cell, int quarters) => Bootstrap.Native.TurnedTile(cell, quarters);

    /// <summary>The tile of a cell, its identifier in the tileset; 0 for none.</summary>
    public static int GetTile(Entity tilemap, int x, int y)
        => Bootstrap.Native.TileAt(Scene.Current.Pointer, tilemap, x, y) & 0x3FFF;

    /// <summary>Paints a cell with a tile of the tileset, mirrored or not; 0 empties it.</summary>
    public static void SetTile(Entity tilemap, int x, int y, int tile, bool flipX = false, bool flipY = false)
        => Bootstrap.Native.SetTile(Scene.Current.Pointer, tilemap, x, y,
                                    tile == 0 ? 0 : (tile & 0x3FFF) | (flipX ? FlipX : 0) | (flipY ? FlipY : 0));

    /// <summary>The cell under a point of the world.</summary>
    public static (int X, int Y) CellAt(Entity tilemap, Vec3 point)
    {
        int x = 0;
        int y = 0;
        Bootstrap.Native.CellAt(Scene.Current.Pointer, tilemap, &point, &x, &y);
        return (x, y);
    }

    /// <summary>The middle of a cell, in the world.</summary>
    public static Vec3 CellCenter(Entity tilemap, int x, int y)
    {
        Vec3 center = default;
        Bootstrap.Native.CellCenter(Scene.Current.Pointer, tilemap, x, y, &center);
        return center;
    }

    /// <summary>The cells across the sides of a cell: four, or six for hexagons and shifted squares.</summary>
    public static (int X, int Y)[] GetNeighbors(Entity tilemap, int x, int y)
    {
        int* cells = stackalloc int[16];
        int count = Bootstrap.Native.TileNeighbors(Scene.Current.Pointer, tilemap, x, y, cells);
        var found = new (int X, int Y)[count];
        for (int index = 0; index < count; ++index)
        {
            found[index] = (cells[index * 2], cells[index * 2 + 1]);
        }
        return found;
    }

    /// <summary>
    /// Paints a stamp of the tileset around a cell, as the editor does; what it leaves empty stays.
    /// False when the tileset has none of that name.
    /// </summary>
    public static bool PlaceStamp(Entity tilemap, string name, int x, int y)
    {
        using var text = new Utf8Buffer(name);
        return Bootstrap.Native.PlaceStamp(Scene.Current.Pointer, tilemap, text.Pointer, x, y) != 0;
    }

    /// <summary>
    /// The entity of the prefab that the tile of a cell put there, while the game runs; none when the
    /// tile has no prefab or the game destroyed it.
    /// </summary>
    public static Entity GetPrefab(Entity tilemap, int x, int y)
        => Bootstrap.Native.TilePrefab(Scene.Current.Pointer, tilemap, x, y);

    /// <summary>How the tile of a cell collides, None for an empty cell.</summary>
    public static TileCollision GetCollision(Entity tilemap, int x, int y)
        => (TileCollision)Bootstrap.Native.TileCollision(Scene.Current.Pointer, tilemap, x, y);

    /// <summary>What the tileset tells the game of the tile of a cell, such as "water"; empty for none.</summary>
    public static string GetData(Entity tilemap, int x, int y)
        => Utf8.ToString(Bootstrap.Native.TileData(Scene.Current.Pointer, tilemap, x, y)) ?? string.Empty;

    /// <summary>
    /// The terrain set of the tile of a cell and the terrain of its middle, as its tileset names
    /// them; (-1, -1) for an empty cell or a tile outside the terrains.
    /// </summary>
    public static (int Set, int Terrain) GetTerrain(Entity tilemap, int x, int y)
    {
        int set = -1;
        int terrain = -1;
        Bootstrap.Native.TileTerrain(Scene.Current.Pointer, tilemap, x, y, &set, &terrain);
        return (set, terrain);
    }

    /// <summary>The terrain set and the terrain of that name in the tileset of the tilemap; (-1, -1) when none has it.</summary>
    public static (int Set, int Terrain) FindTerrain(Entity tilemap, string name)
    {
        using var text = new Utf8Buffer(name);
        int set = -1;
        int terrain = -1;
        Bootstrap.Native.FindTerrain(Scene.Current.Pointer, tilemap, text.Pointer, &set, &terrain);
        return (set, terrain);
    }

    /// <summary>
    /// Paints cells with a terrain of a terrain set, or empties them with -1: each cell takes the tile
    /// that matches the cells around it, which change their tiles to match in turn, as the Terrain
    /// brush of the editor paints.
    /// </summary>
    public static void SetTerrain(Entity tilemap, ReadOnlySpan<(int X, int Y)> cells, int set, int terrain)
        => PaintTerrain(tilemap, cells, set, terrain, false);

    public static void SetTerrain(Entity tilemap, int x, int y, int set, int terrain)
        => PaintTerrain(tilemap, new[] { (x, y) }, set, terrain, false);

    /// <summary>
    /// The same along a path: each cell joins only the one before it and the one after it, in the
    /// order given, as a road or a river does.
    /// </summary>
    public static void SetTerrainPath(Entity tilemap, ReadOnlySpan<(int X, int Y)> cells, int set, int terrain)
        => PaintTerrain(tilemap, cells, set, terrain, true);

    private static void PaintTerrain(Entity tilemap, ReadOnlySpan<(int X, int Y)> cells, int set, int terrain, bool path)
    {
        if (cells.IsEmpty)
        {
            return;
        }
        // Two numbers a cell, whatever the layout of the tuples.
        var packed = new int[cells.Length * 2];
        for (int index = 0; index < cells.Length; ++index)
        {
            packed[index * 2] = cells[index].X;
            packed[index * 2 + 1] = cells[index].Y;
        }
        fixed (int* pointer = packed)
        {
            Bootstrap.Native.PaintTerrain(Scene.Current.Pointer, tilemap, pointer, cells.Length, set, terrain, path ? 1 : 0);
        }
    }
}

/// <summary>
/// The particles of the game: the ParticleEmitter components of the scene, which emit by themselves
/// when they play on start, and which code plays, stops and bursts.
/// </summary>
public static unsafe class Particles
{
    /// <summary>Emits again from the start of a cycle, with its burst.</summary>
    public static void Play(Entity emitter) => Bootstrap.Native.PlayParticles(Scene.Current.Pointer, emitter);

    /// <summary>Stops emitting; the particles alive finish their life, or vanish with clear.</summary>
    public static void Stop(Entity emitter, bool clear = false) => Bootstrap.Native.StopParticles(emitter, clear ? 1 : 0);

    /// <summary>Holds the emitter and its particles where they are.</summary>
    public static void Pause(Entity emitter) => Bootstrap.Native.PauseParticles(emitter);

    public static void Resume(Entity emitter) => Bootstrap.Native.ResumeParticles(emitter);

    /// <summary>Emits particles at once, whether the emitter plays or not: sparks where a ball lands.</summary>
    public static void Emit(Entity emitter, int count) => Bootstrap.Native.EmitParticles(Scene.Current.Pointer, emitter, count);

    /// <summary>While it emits, or particles it emitted are alive.</summary>
    public static bool IsPlaying(Entity emitter) => Bootstrap.Native.AreParticlesPlaying(emitter) != 0;

    /// <summary>The particles alive.</summary>
    public static int Count(Entity emitter) => Bootstrap.Native.ParticleCount(emitter);

    /// <summary>What pulls every particle down, times the gravity of its emitter: (0, -9.81, 0) at first.</summary>
    public static Vec3 Gravity
    {
        get
        {
            Vec3 gravity;
            Bootstrap.Native.ParticleGravity(&gravity);
            return gravity;
        }
        set => Bootstrap.Native.SetParticleGravity(&value);
    }
}

/// <summary>
/// The interface of the game: the canvases of the scene, what the player clicked this frame, and
/// where the focus sits for the keyboard and the pad.
/// </summary>
public static unsafe class Ui
{
    /// <summary>
    /// Whether a button carrying this action was clicked during this frame. As many buttons as
    /// needed may share an action: any of them answers.
    /// </summary>
    public static bool WasClicked(string action)
    {
        using var text = new Utf8Buffer(action);
        return Bootstrap.Native.UiClickedAction(text.Pointer) != 0;
    }

    /// <summary>Whether that very button was clicked during this frame.</summary>
    public static bool WasClicked(Entity entity) => Bootstrap.Native.UiClickedEntity(entity) != 0;

    /// <summary>
    /// Whether a slider carrying this action was moved, or a toggle carrying it turned over,
    /// during this frame. The value itself is read from the component of the element.
    /// </summary>
    public static bool WasChanged(string action)
    {
        using var text = new Utf8Buffer(action);
        return Bootstrap.Native.UiChangedAction(text.Pointer) != 0;
    }

    /// <summary>
    /// Whether a field carrying this action was ended with Enter during this frame. What was
    /// typed is the text of the UiText of the field.
    /// </summary>
    public static bool WasSubmitted(string action)
    {
        using var text = new Utf8Buffer(action);
        return Bootstrap.Native.UiSubmittedAction(text.Pointer) != 0;
    }

    /// <summary>The field being typed into, or an invalid entity.</summary>
    public static Entity EditedField => Bootstrap.Native.UiEditedField();

    /// <summary>Whether the player asked to go back this frame: Escape, or the east button.</summary>
    public static bool WasCancelled() => Bootstrap.Native.UiCancelled() != 0;

    /// <summary>The button under the pointer, or an invalid entity.</summary>
    public static Entity Hovered => Bootstrap.Native.UiHovered();

    /// <summary>The button the keyboard and the pad act on, or an invalid entity.</summary>
    public static Entity Focused
    {
        get => Bootstrap.Native.UiFocused();
        set => Bootstrap.Native.UiSetFocus(Scene.Current.Pointer, value);
    }

    /// <summary>
    /// Whether the pointer rests on the interface, which a game reads before acting on a click of
    /// its own.
    /// </summary>
    public static bool PointerOverInterface => Bootstrap.Native.UiPointerOverInterface() != 0;

    /// <summary>
    /// Whether a button carrying this action was clicked twice in a row, quickly, during this
    /// frame. The second click also counts as a click.
    /// </summary>
    public static bool WasDoubleClicked(string action)
    {
        using var text = new Utf8Buffer(action);
        return Bootstrap.Native.UiDoubleClickedAction(text.Pointer) != 0;
    }

    /// <summary>Whether that very button was clicked twice in a row, quickly, during this frame.</summary>
    public static bool WasDoubleClicked(Entity entity) => Bootstrap.Native.UiDoubleClickedEntity(entity) != 0;

    /// <summary>Opens a popup (UiPopup) where its anchors put it.</summary>
    public static void OpenPopup(Entity popup) => Bootstrap.Native.UiOpenPopup(Scene.Current.Pointer, popup, null);

    /// <summary>Opens a popup with its top left corner at a point of the screen, in pixels.</summary>
    public static void OpenPopup(Entity popup, Vec2 at) => Bootstrap.Native.UiOpenPopup(Scene.Current.Pointer, popup, &at);

    /// <summary>Closes a popup. Menus close by themselves; a modal stays until it is closed.</summary>
    public static void ClosePopup(Entity popup) => Bootstrap.Native.UiClosePopup(Scene.Current.Pointer, popup);

    /// <summary>Whether a popup is open.</summary>
    public static bool IsPopupOpen(Entity popup) => Bootstrap.Native.UiPopupOpen(Scene.Current.Pointer, popup) != 0;

    /// <summary>
    /// The element whose UiContextMenu opened the last context menu, such as the row of a list,
    /// which the entries of the menu act on.
    /// </summary>
    public static Entity ContextTarget => Bootstrap.Native.UiContextTarget();

    /// <summary>
    /// The value of a plot (UiPlot) the pointer is over, from 0: the bar under it, or the point of
    /// the line nearest across; -1 when the pointer is elsewhere.
    /// </summary>
    public static int PlotValueAt(Entity plot) => Bootstrap.Native.UiPlotValueAt(Scene.Current.Pointer, plot);

    /// <summary>
    /// Whether something was dropped during this frame on a drop target (UiDropTarget) carrying
    /// this action. What was dropped is in <see cref="Dropped"/>.
    /// </summary>
    public static bool WasDropped(string action)
    {
        using var text = new Utf8Buffer(action);
        return Bootstrap.Native.UiDroppedAction(text.Pointer) != 0;
    }

    /// <summary>Whether something was dropped on that very target during this frame.</summary>
    public static bool WasDropped(Entity target) => Bootstrap.Native.UiDroppedEntity(target) != 0;

    /// <summary>The last drop of this frame, or null when nothing was dropped.</summary>
    public static UiDrop? Dropped
    {
        get
        {
            Entity target = Bootstrap.Native.UiDropTarget();
            if (!target.IsValid)
            {
                return null;
            }
            Vec2 at;
            Bootstrap.Native.UiDropPosition(&at);
            return new UiDrop(Bootstrap.Native.UiDropSource(), target, Utf8.ToString(Bootstrap.Native.UiDropType()) ?? string.Empty,
                              Utf8.ToString(Bootstrap.Native.UiDropData()) ?? string.Empty, at);
        }
    }

    /// <summary>The drag source (UiDragSource) the pointer carries, or an invalid entity.</summary>
    public static Entity Carried => Bootstrap.Native.UiCarried();

    /// <summary>
    /// Colours runs of the text of an area (UiTextArea): the words of a language, the names of a
    /// log. Positions count characters of its text, as <c>string.IndexOf</c> does; the letters out
    /// of every run keep the colour of the UiText. The runs stay until the next call and do not
    /// follow the text when it changes: a script gives them again then, for the lines in view
    /// (<see cref="VisibleTextLines"/>) when the text is long.
    /// </summary>
    public static void SetTextColors(Entity area, ReadOnlySpan<UiTextSpan> spans)
    {
        fixed (UiTextSpan* pointer = spans)
        {
            Bootstrap.Native.UiSetTextSpans(Scene.Current.Pointer, area, 0, pointer, spans.Length);
        }
    }

    /// <summary>
    /// Runs drawn behind the letters of an area, such as what a search found, which stay until the
    /// next call.
    /// </summary>
    public static void SetTextHighlights(Entity area, ReadOnlySpan<UiTextSpan> highlights)
    {
        fixed (UiTextSpan* pointer = highlights)
        {
            Bootstrap.Native.UiSetTextSpans(Scene.Current.Pointer, area, 1, pointer, highlights.Length);
        }
    }

    /// <summary>
    /// Lines an area marks at their left and underlines, such as an error, which stay until the
    /// next call.
    /// </summary>
    public static void SetTextMarks(Entity area, ReadOnlySpan<UiTextLineMark> marks)
    {
        fixed (UiTextLineMark* pointer = marks)
        {
            Bootstrap.Native.UiSetTextMarks(Scene.Current.Pointer, area, pointer, marks.Length);
        }
    }

    /// <summary>
    /// The first line an area shows, from 0, and how many it shows: the ones worth colouring.
    /// Nothing before the area was first laid out.
    /// </summary>
    public static (int First, int Count) VisibleTextLines(Entity area)
    {
        int first = 0;
        int count = 0;
        Bootstrap.Native.UiVisibleTextLines(Scene.Current.Pointer, area, &first, &count);
        return (first, count);
    }
}

/// <summary>
/// What a drop target took: the drag source it came from, the target, the type and data of the
/// source, and where it was let go in the target, from (0, 0) at its top left corner to (1, 1).
/// </summary>
public readonly record struct UiDrop(Entity Source, Entity Target, string Type, string Data, Vec2 At);

/// <summary>
/// A run of the text of an area, from <c>Start</c> up to <c>End</c> in characters of its text, and
/// its colour, as the colours of the UiText are given.
/// </summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct UiTextSpan(int Start, int End, Vec4 Color);

/// <summary>A line of an area, from 0, and the colour it is marked in.</summary>
[StructLayout(LayoutKind.Sequential)]
public readonly record struct UiTextLineMark(int Line, Vec4 Color);
