using System.Runtime.InteropServices;
using System.Text;

namespace Devex;

/// <summary>
/// The engine functions the C# side calls, in the order of NativeApi in the engine's ManagedGame.cpp.
/// Filled by the engine when it starts the runtime.
/// </summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct NativeApi
{
    public delegate* unmanaged<int, byte*, void> Log;

    public delegate* unmanaged<void*, nuint, Entity**, int> ComponentEntities;
    public delegate* unmanaged<void*, nuint, Entity, void*> FindComponent;
    public delegate* unmanaged<void*, nuint, Entity, void*> AddComponent;
    public delegate* unmanaged<void*, nuint, Entity, void> RemoveComponent;
    public delegate* unmanaged<byte*, long> ComponentIndex;
    public delegate* unmanaged<ulong> RegistryGeneration;
    public delegate* unmanaged<nuint, ulong> ComponentLayoutHash;
    public delegate* unmanaged<void*, byte*> ReadString;
    public delegate* unmanaged<void*, byte*, void> WriteString;
    public delegate* unmanaged<nuint, int, void*, nuint> ListSize;
    public delegate* unmanaged<nuint, int, void*, nuint, void*> ListElement;
    public delegate* unmanaged<nuint, int, void*, nuint, void> ListResize;
    public delegate* unmanaged<nuint, int, void*, nuint, void> ListInsert;
    public delegate* unmanaged<nuint, int, void*, nuint, void> ListErase;
    public delegate* unmanaged<void*, Uuid*, Entity> ResolveEntity;
    public delegate* unmanaged<void*, Entity, Uuid*, void> EntityUuid;

    public delegate* unmanaged<void*, byte*, Entity> CreateEntity;
    public delegate* unmanaged<void*, Entity, void> DestroyEntity;
    public delegate* unmanaged<void*, Entity, int> IsAlive;
    public delegate* unmanaged<void*, Entity, byte*> EntityName;
    public delegate* unmanaged<void*, Entity, byte*, void> SetEntityName;
    public delegate* unmanaged<void*, byte*, Entity> FindEntity;
    public delegate* unmanaged<void*, Entity> FirstRoot;
    public delegate* unmanaged<void*, byte*, Entity> FindGlobal;
    public delegate* unmanaged<void*, Entity, Entity> Parent;
    public delegate* unmanaged<void*, Entity, Entity> FirstChild;
    public delegate* unmanaged<void*, Entity, Entity> NextSibling;
    public delegate* unmanaged<void*, Entity, Entity, void> SetParent;
    public delegate* unmanaged<void*, Entity, void*> TransformOf;
    public delegate* unmanaged<void*, Entity, float*> WorldPositionOf;
    public delegate* unmanaged<void*, Entity, float*> WorldMatrixOf;

    public delegate* unmanaged<int, int> IsKeyDown;
    public delegate* unmanaged<int, int> WasKeyPressed;
    public delegate* unmanaged<int, int> IsMouseButtonDown;
    public delegate* unmanaged<int, int> WasMouseButtonPressed;
    public delegate* unmanaged<float*, void> MouseDelta;
    public delegate* unmanaged<float*, void> MousePosition;
    public delegate* unmanaged<int> IsMouseCaptured;
    public delegate* unmanaged<int, void> SetMouseCaptured;

    public delegate* unmanaged<void> RequestQuit;
    public delegate* unmanaged<Uuid*, void> LoadScene;
    public delegate* unmanaged<void*, Uuid*, Entity, Entity> InstantiatePrefab;
    public delegate* unmanaged<byte*, Uuid*, int> FindAsset;
    public delegate* unmanaged<float*, void> WindowSize;

    public delegate* unmanaged<Vec3*, Vec3*, float, uint, Entity, RayHit*, int> Raycast;
    public delegate* unmanaged<Vec3*, float, Vec3*, float, uint, Entity, RayHit*, int> SphereCast;
    public delegate* unmanaged<Vec3*, float, uint, Entity, Entity**, int> OverlapSphere;
    public delegate* unmanaged<Entity, Vec3*, void> AddForce;
    public delegate* unmanaged<Entity, Vec3*, void> AddTorque;
    public delegate* unmanaged<Entity, Vec3*, void> AddImpulse;
    public delegate* unmanaged<Entity, Vec3*, Vec3*, void> AddImpulseAt;
    public delegate* unmanaged<Contact**, int> Contacts;

    public delegate* unmanaged<void*, Entity, void> PlaySound;
    public delegate* unmanaged<Entity, void> StopSound;
    public delegate* unmanaged<Entity, void> PauseSound;
    public delegate* unmanaged<Entity, void> ResumeSound;
    public delegate* unmanaged<Entity, int> IsSoundPlaying;
    public delegate* unmanaged<Uuid*, Vec3*, float, uint, int, void> PlayOneShot;
    public delegate* unmanaged<byte*, float> GroupVolume;
    public delegate* unmanaged<byte*, float, int> SetGroupVolume;

    public delegate* unmanaged<void*, Entity, Uuid*, float, void> PlayAnimation;
    public delegate* unmanaged<Entity, void> StopAnimation;
    public delegate* unmanaged<Entity, void> PauseAnimation;
    public delegate* unmanaged<Entity, void> ResumeAnimation;
    public delegate* unmanaged<Entity, int> IsAnimationPlaying;
    public delegate* unmanaged<Entity, float> AnimationTime;
    public delegate* unmanaged<void*, Entity, float, void> SetAnimationTime;

    public delegate* unmanaged<byte*, int> UiClickedAction;
    public delegate* unmanaged<Entity, int> UiClickedEntity;
    public delegate* unmanaged<int> UiCancelled;
    public delegate* unmanaged<Entity> UiHovered;
    public delegate* unmanaged<Entity> UiFocused;
    public delegate* unmanaged<void*, Entity, void> UiSetFocus;
    public delegate* unmanaged<int> UiPointerOverInterface;
    public delegate* unmanaged<byte*, int> UiChangedAction;
    public delegate* unmanaged<byte*, int> UiSubmittedAction;
    public delegate* unmanaged<Entity> UiEditedField;
    public delegate* unmanaged<int> ProfileEnabled;
    public delegate* unmanaged<byte*, void> ProfileBegin;
    public delegate* unmanaged<void> ProfileEnd;
    public delegate* unmanaged<Uuid*, void> LoadSceneInBackground;
    public delegate* unmanaged<float> SceneLoadingProgress;
    public delegate* unmanaged<Uuid*, void> PreloadAsset;
    public delegate* unmanaged<Uuid*, int> IsAssetReady;
    public delegate* unmanaged<byte*, int, int> ActionState;
    public delegate* unmanaged<byte*, float*, int> ActionAxis;
    public delegate* unmanaged<byte*, float*, int> ActionVector;
    public delegate* unmanaged<byte*, int, int> SetInputContextActive;
    public delegate* unmanaged<byte*, int> IsInputContextActive;
    public delegate* unmanaged<byte*, int> BindingCount;
    public delegate* unmanaged<byte*, int, byte*> BindingLabel;
    public delegate* unmanaged<byte*, int, int> ListenForBinding;
    public delegate* unmanaged<int> IsListeningForBinding;
    public delegate* unmanaged<void> StopListeningForBinding;
    public delegate* unmanaged<void> ResetBindings;
    public delegate* unmanaged<byte*, nuint*, int, int> RegisterSaveType;
    public delegate* unmanaged<int, void*> CreateSaveObject;
    public delegate* unmanaged<int, void*, void> DestroySaveObject;
    public delegate* unmanaged<byte*, int, void*, byte*, int, int, int, byte**, int> WriteSave;
    public delegate* unmanaged<byte*, int, void*, int, byte**, int> ReadSave;
    public delegate* unmanaged<int> SaveSlots;
    public delegate* unmanaged<int, NativeSaveSlot*, int> SaveSlotAt;
    public delegate* unmanaged<byte*, NativeSaveSlot*, int> FindSaveSlot;
    public delegate* unmanaged<byte*, int> DeleteSave;
    public delegate* unmanaged<byte*> RestoredSlot;
    public delegate* unmanaged<double> PlayTime;
    public delegate* unmanaged<byte*, Uuid*, void> SaveThumbnail;
    public delegate* unmanaged<int> SettingsFullscreen;
    public delegate* unmanaged<int, void> SetSettingsFullscreen;
    public delegate* unmanaged<int> SettingsVsync;
    public delegate* unmanaged<int, void> SetSettingsVsync;
    public delegate* unmanaged<byte*, float> SettingsVolume;
    public delegate* unmanaged<byte*, float, int> SetSettingsVolume;
    public delegate* unmanaged<byte*, int*, int> SettingsBool;
    public delegate* unmanaged<byte*, long*, int> SettingsInteger;
    public delegate* unmanaged<byte*, double*, int> SettingsNumber;
    public delegate* unmanaged<byte*, byte*> SettingsString;
    public delegate* unmanaged<byte*, int, void> SetSettingsBool;
    public delegate* unmanaged<byte*, long, void> SetSettingsInteger;
    public delegate* unmanaged<byte*, double, void> SetSettingsNumber;
    public delegate* unmanaged<byte*, byte*, void> SetSettingsString;
    public delegate* unmanaged<byte*, int> RemoveSettingsValue;
    public delegate* unmanaged<void*, Tween.NativeTween*, byte**, ulong> PlayTween;
    public delegate* unmanaged<void*, Tween.NativeTween*, int, float*, int, byte**, ulong> PlaySequence;
    public delegate* unmanaged<void*, Entity, byte**, ulong> PlayTweener;
    public delegate* unmanaged<ulong, int, void> KillTween;
    public delegate* unmanaged<ulong, void> PauseTween;
    public delegate* unmanaged<ulong, void> ResumeTween;
    public delegate* unmanaged<ulong, int> IsTweenPlaying;
    public delegate* unmanaged<void*, Entity, void> PlayParticles;
    public delegate* unmanaged<Entity, int, void> StopParticles;
    public delegate* unmanaged<Entity, void> PauseParticles;
    public delegate* unmanaged<Entity, void> ResumeParticles;
    public delegate* unmanaged<void*, Entity, int, void> EmitParticles;
    public delegate* unmanaged<Entity, int> AreParticlesPlaying;
    public delegate* unmanaged<Entity, int> ParticleCount;
    public delegate* unmanaged<void*, Entity, int, int, int> TileAt;
    public delegate* unmanaged<void*, Entity, int, int, int, void> SetTile;
    public delegate* unmanaged<void*, Entity, Vec3*, int*, int*, void> CellAt;
    public delegate* unmanaged<void*, Entity, int, int, Vec3*, void> CellCenter;
    public delegate* unmanaged<void*, Entity, int, int, int> TileCollision;
    public delegate* unmanaged<void*, Entity, int, int, byte*> TileData;
    public delegate* unmanaged<Vec2*, Vec2*, float, uint, Entity, RayHit2D*, int> Raycast2D;
    public delegate* unmanaged<Vec2*, float, uint, Entity, Entity**, int> OverlapCircle2D;
    public delegate* unmanaged<Entity, Vec2*, void> AddForce2D;
    public delegate* unmanaged<Entity, float, void> AddTorque2D;
    public delegate* unmanaged<Entity, Vec2*, void> AddImpulse2D;
    public delegate* unmanaged<Entity, byte*, int, float, void> SetAnimatorParameter;
    public delegate* unmanaged<Entity, byte*, float*, int> AnimatorParameter;
    public delegate* unmanaged<Entity, float*, byte*> AnimatorState;
    public delegate* unmanaged<Entity, Vec3*, int> NavSetDestination;
    public delegate* unmanaged<Entity, void> NavStop;
    public delegate* unmanaged<Entity, int> NavHasDestination;
    public delegate* unmanaged<Entity, float> NavRemainingDistance;
    public delegate* unmanaged<Vec3*, Vec3*, Vec3**, int> NavFindPath;
    public delegate* unmanaged<Vec3*, float, Vec3*, int> NavSamplePosition;
    public delegate* unmanaged<Vec3*, Vec3*, Vec3*, Vec3*, int> NavRaycast;
    public delegate* unmanaged<void*, Entity, Vec2*, void> UiOpenPopup;
    public delegate* unmanaged<void*, Entity, void> UiClosePopup;
    public delegate* unmanaged<void*, Entity, int> UiPopupOpen;
    public delegate* unmanaged<Entity> UiContextTarget;
    public delegate* unmanaged<byte*, int> UiDoubleClickedAction;
    public delegate* unmanaged<Entity, int> UiDoubleClickedEntity;
    public delegate* unmanaged<byte*, int> UiDroppedAction;
    public delegate* unmanaged<Entity, int> UiDroppedEntity;
    public delegate* unmanaged<Entity> UiDropSource;
    public delegate* unmanaged<Entity> UiDropTarget;
    public delegate* unmanaged<byte*> UiDropType;
    public delegate* unmanaged<byte*> UiDropData;
    public delegate* unmanaged<Entity> UiCarried;
    public delegate* unmanaged<Vec2*, void> UiDropPosition;
    public delegate* unmanaged<void*, Entity, int> UiPlotValueAt;
    public delegate* unmanaged<void*, Entity, int, UiTextSpan*, int, void> UiSetTextSpans;
    public delegate* unmanaged<void*, Entity, UiTextLineMark*, int, void> UiSetTextMarks;
    public delegate* unmanaged<void*, Entity, int*, int*, void> UiVisibleTextLines;
    public delegate* unmanaged<byte*> Language;
    public delegate* unmanaged<byte*, void> SetLanguage;
    public delegate* unmanaged<int> LanguageCount;
    public delegate* unmanaged<int, byte*> LanguageAt;
    public delegate* unmanaged<byte*> FallbackLanguage;
    public delegate* unmanaged<byte*, byte*> Translate;
    public delegate* unmanaged<byte*, byte*> LanguageName;
    public delegate* unmanaged<void*, Entity, int, int, int*, int*, void> TileTerrain;
    public delegate* unmanaged<void*, Entity, byte*, int*, int*, void> FindTerrain;
    public delegate* unmanaged<void*, Entity, int*, int, int, int, int, void> PaintTerrain;
    public delegate* unmanaged<JointBreak**, int> BrokenJoints;
    public delegate* unmanaged<Uuid*, byte*, Vec4*, byte**, int> SetShaderParameter;
    public delegate* unmanaged<Uuid*, byte*, Uuid*, byte**, int> SetShaderTexture;
    public delegate* unmanaged<Uuid*, byte*, Vec4*, int> ShaderParameter;
    public delegate* unmanaged<void*, Entity, byte*, Vec4*, int> SetInstanceShaderParameter;
    public delegate* unmanaged<void*, Entity, byte*, Vec4*, int> InstanceShaderParameter;
    public delegate* unmanaged<void*, Entity, byte*, int> ResetInstanceShaderParameter;
    public delegate* unmanaged<NativeAnimationEvent**, int> AnimationEvents;
    public delegate* unmanaged<Entity, byte*, float, void> SetAnimatorLayerWeight;
    public delegate* unmanaged<Entity, byte*, float*, int> AnimatorLayerWeight;
    public delegate* unmanaged<Entity, byte*, float*, byte*> AnimatorLayerState;
    public delegate* unmanaged<NativeAnimationEvent**, int> FinishedAnimations;

    public delegate* unmanaged<int, int, void> SetWindowSize;
    public delegate* unmanaged<byte*, void> SetWindowTitle;
    public delegate* unmanaged<int> WindowState;
    public delegate* unmanaged<int, void> SetWindowFullscreen;
    public delegate* unmanaged<void> MaximizeWindow;
    public delegate* unmanaged<void> RestoreWindow;
    public delegate* unmanaged<void> CenterWindow;
    public delegate* unmanaged<float> WindowDisplayScale;
    public delegate* unmanaged<void*, Entity, Vec3*, float*, int> TerrainHeight;
    public delegate* unmanaged<void*, Entity, Vec3*, Vec3*, int> TerrainNormal;
    public delegate* unmanaged<void*, Entity, Vec3*, int> TerrainHole;
    public delegate* unmanaged<void*, Entity, Vec3*, Vec3*, float, TerrainHit*, int> TerrainRaycast;
    public delegate* unmanaged<Uuid*, byte*> AssetName;
    public delegate* unmanaged<Uuid*, byte*> AssetTypeName;
    public delegate* unmanaged<Uuid*, float, float*, int> CurveValue;
    public delegate* unmanaged<Uuid*, MeshVertex**, int*, uint**, int*, int> MeshData;
    public delegate* unmanaged<Uuid*, int*, int> TextureSize;
    public delegate* unmanaged<Uuid*, float*, int> SpriteSize;
    public delegate* unmanaged<Uuid*, double> AudioClipLength;
    public delegate* unmanaged<Vec3*, void> ParticleGravity;
    public delegate* unmanaged<Vec3*, void> SetParticleGravity;
    public delegate* unmanaged<Vec3*, Vec3*, float, uint, RayHit*, int> RaycastSolid;
    public delegate* unmanaged<int, int, int> MultiplayerHost;
    public delegate* unmanaged<byte*, int, int> MultiplayerJoin;
    public delegate* unmanaged<void> MultiplayerLeave;
    public delegate* unmanaged<int> MultiplayerState;
    public delegate* unmanaged<int> MultiplayerIsHost;
    public delegate* unmanaged<uint> MultiplayerLocalPeer;
    public delegate* unmanaged<uint*, int, int> MultiplayerPeers;
    public delegate* unmanaged<int, int*, uint*, int> MultiplayerEvent;
    public delegate* unmanaged<int, byte*, int, int> MultiplayerEventBytes;
    public delegate* unmanaged<byte*, int, void> MultiplayerDeclareRpc;
    public delegate* unmanaged<uint, byte*, int, int> MultiplayerSendRpc;
    public delegate* unmanaged<byte*, int, void> MultiplayerLoopbackRpc;
    public delegate* unmanaged<void*, Entity, uint, void> MultiplayerSetAuthority;
    public delegate* unmanaged<Uuid*, uint> MultiplayerAuthority;
    public delegate* unmanaged<uint> MultiplayerTestInstance;
    public delegate* unmanaged<void*, Entity, float> PathLength;
    public delegate* unmanaged<void*, Entity, float, Vec3*, void> PathPositionAt;
    public delegate* unmanaged<void*, Entity, float, Vec3*, void> PathDirectionAt;
    public delegate* unmanaged<void*, Entity, Vec3*, float> PathClosestDistance;
    public delegate* unmanaged<void*, Entity, GridCoordinates*, int, int, void> GridSet;
    public delegate* unmanaged<void*, Entity, GridCoordinates*, int> GridRemove;
    public delegate* unmanaged<void*, Entity, GridCoordinates*, int*, int*, int> GridGet;
    public delegate* unmanaged<void*, Entity, Vec3*, GridCoordinates*, void> GridCellAt;
    public delegate* unmanaged<void*, Entity, GridCoordinates*, Vec3*, void> GridPositionOf;
    public delegate* unmanaged<float> TimeScale;
    public delegate* unmanaged<float, void> SetTimeScale;
    public delegate* unmanaged<int> SettingsMaxFrameRate;
    public delegate* unmanaged<int, void> SetSettingsMaxFrameRate;
    public delegate* unmanaged<int*, void> SettingsWindowSize;
    public delegate* unmanaged<int, int, void> SetSettingsWindowSize;
    public delegate* unmanaged<float*, void> WindowUsableSize;
    public delegate* unmanaged<float> FrameRate;
    public delegate* unmanaged<int> SettingsWindowMode;
    public delegate* unmanaged<int, void> SetSettingsWindowMode;
    public delegate* unmanaged<int> MouseMode;
    public delegate* unmanaged<int, void> SetMouseMode;
    public delegate* unmanaged<int> TouchCount;
    public delegate* unmanaged<int, ulong*, float*, int*, int> TouchAt;
    public delegate* unmanaged<nuint, int*, int, int> ComponentFieldOffsets;
    public delegate* unmanaged<byte*, double*, byte**, int> ProjectSetting;
    public delegate* unmanaged<byte*, int> BusMute;
    public delegate* unmanaged<byte*, int, int> SetBusMute;
    public delegate* unmanaged<byte*, int, int> BusEffectEnabled;
    public delegate* unmanaged<byte*, int, int, int> SetBusEffectEnabled;
    public delegate* unmanaged<void*, Entity*, void> PrimaryCamera;
    public delegate* unmanaged<void*, Vec2*, float, Vec3*, void> ScreenToWorld;
    public delegate* unmanaged<void*, Vec3*, Vec2*, int> WorldToScreen;
    public delegate* unmanaged<int, int, int> TurnedTile;
    public delegate* unmanaged<void*, Entity, int, int, int*, int> TileNeighbors;
    public delegate* unmanaged<void*, Entity, byte*, int, int, int> PlaceStamp;
    public delegate* unmanaged<void*, Entity, int, int, Entity> TilePrefab;
}

/// <summary>An event an animation passed, as the engine gives it: its name lives until the next frame.</summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct NativeAnimationEvent
{
    public Entity Entity;
    public byte* Name;
}

/// <summary>The C# functions the engine calls. Filled by the runtime when it starts.</summary>
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct ManagedApi
{
    public delegate* unmanaged<byte*, byte**, int> LoadGame;
    public delegate* unmanaged<void> UnloadGame;
    public delegate* unmanaged<byte*, nuint, nuint*, int, void> SetTypeLayout;
    public delegate* unmanaged<void*, int, float, void> RunPhase;
    public delegate* unmanaged<byte*, void*, void> ApplyDefaults;
    public delegate* unmanaged<int> IsDebuggerAttached;
    public delegate* unmanaged<void*, byte*, Entity*, int, int> RunEditorCommand;
}

[StructLayout(LayoutKind.Sequential)]
internal unsafe struct BootstrapArguments
{
    // Changes with the function tables, so that an engine and a runtime of different builds refuse
    // each other.
    public int Version;
    public NativeApi* Native;
    public ManagedApi* Managed;
}

/// <summary>What the engine calls into: filling the function tables, then the game itself. Not meant for game code.</summary>
[System.ComponentModel.EditorBrowsable(System.ComponentModel.EditorBrowsableState.Never)]
public static unsafe class Bootstrap
{
    internal const int Version = 44;

    internal static NativeApi Native;
    private static byte[]? _description;
    private static GCHandle _descriptionHandle;

    /// <summary>Entry point of the runtime, called once by the engine with the function tables.</summary>
    [UnmanagedCallersOnly]
    public static int Initialize(nint arguments, int size)
    {
        if (arguments == 0 || size < sizeof(BootstrapArguments))
        {
            return -1;
        }
        var bootstrap = (BootstrapArguments*)arguments;
        if (bootstrap->Version != Version)
        {
            return -2;
        }
        Native = *bootstrap->Native;
        bootstrap->Managed->LoadGame = &LoadGame;
        bootstrap->Managed->UnloadGame = &UnloadGame;
        bootstrap->Managed->SetTypeLayout = &SetTypeLayout;
        bootstrap->Managed->RunPhase = &RunPhase;
        bootstrap->Managed->ApplyDefaults = &ApplyDefaults;
        bootstrap->Managed->IsDebuggerAttached = &IsDebuggerAttached;
        bootstrap->Managed->RunEditorCommand = &RunEditorCommand;
        return 0;
    }

    [UnmanagedCallersOnly]
    private static int RunEditorCommand(void* scene, byte* id, Entity* selection, int count)
    {
        try
        {
            return GameRuntime.RunEditorCommand(scene, Utf8.ToString(id) ?? string.Empty,
                new ReadOnlySpan<Entity>(selection, count).ToArray()) ? 0 : -1;
        }
        catch (Exception exception)
        {
            Log.Error($"Editor addon command failed: {exception}");
            return -1;
        }
    }

    [UnmanagedCallersOnly]
    private static int LoadGame(byte* assemblyPath, byte** description)
    {
        try
        {
            string path = Utf8.ToString(assemblyPath) ?? string.Empty;
            string text = GameRuntime.Load(path);
            // Pinned until the next load, so that the engine can read it after this call.
            ReleaseDescription();
            _description = Utf8.ToBytes(text);
            _descriptionHandle = GCHandle.Alloc(_description, GCHandleType.Pinned);
            *description = (byte*)_descriptionHandle.AddrOfPinnedObject();
            return 0;
        }
        catch (Exception exception)
        {
            Log.Error($"Cannot load the game code: {exception}");
            return -1;
        }
    }

    [UnmanagedCallersOnly]
    private static void UnloadGame()
    {
        try
        {
            GameRuntime.Unload();
            ReleaseDescription();
        }
        catch (Exception exception)
        {
            Log.Error($"Cannot unload the game code: {exception}");
        }
    }

    private static void ReleaseDescription()
    {
        if (_descriptionHandle.IsAllocated)
        {
            _descriptionHandle.Free();
        }
        _description = null;
    }

    [UnmanagedCallersOnly]
    private static void SetTypeLayout(byte* typeName, nuint typeIndex, nuint* offsets, int count)
    {
        try
        {
            var fieldOffsets = new int[count];
            for (int index = 0; index < count; ++index)
            {
                fieldOffsets[index] = (int)offsets[index];
            }
            GameRuntime.SetTypeLayout(Utf8.ToString(typeName) ?? string.Empty, typeIndex, fieldOffsets);
        }
        catch (Exception exception)
        {
            Log.Error($"Cannot bind the fields of a component: {exception}");
        }
    }

    [UnmanagedCallersOnly]
    private static void RunPhase(void* scene, int phase, float delta)
    {
        try
        {
            GameRuntime.RunPhase(scene, (SystemPhase)(phase & 0xff), delta, (phase & 0x100) != 0, (phase & 0x200) != 0);
        }
        catch (Exception exception)
        {
            // The runtime catches the errors of the game; this is one of the runtime itself.
            Log.Error($"The C# runtime failed: {exception}");
        }
    }

    [UnmanagedCallersOnly]
    private static void ApplyDefaults(byte* typeName, void* component)
    {
        try
        {
            GameRuntime.ApplyDefaults(Utf8.ToString(typeName) ?? string.Empty, component);
        }
        catch (Exception exception)
        {
            Log.Error($"Cannot give a component its default values: {exception}");
        }
    }

    [UnmanagedCallersOnly]
    private static int IsDebuggerAttached() => System.Diagnostics.Debugger.IsAttached ? 1 : 0;
}

/// <summary>UTF-8 strings, as the engine passes them.</summary>
internal static unsafe class Utf8
{
    public static string? ToString(byte* text)
    {
        return text == null ? null : Marshal.PtrToStringUTF8((nint)text);
    }

    public static byte[] ToBytes(string text)
    {
        int count = Encoding.UTF8.GetByteCount(text);
        var bytes = new byte[count + 1];
        Encoding.UTF8.GetBytes(text, bytes);
        bytes[count] = 0;
        return bytes;
    }
}

/// <summary>A string as the engine reads it: zero-terminated UTF-8, freed at the end of the call.</summary>
internal readonly unsafe ref struct Utf8Buffer(string? text) : IDisposable
{
    private readonly nint _pointer = text == null ? 0 : Marshal.StringToCoTaskMemUTF8(text);

    public byte* Pointer => (byte*)_pointer;

    public void Dispose()
    {
        if (_pointer != 0)
        {
            Marshal.FreeCoTaskMem(_pointer);
        }
    }
}

/// <summary>The engine's log, which the editor shows in its output panel.</summary>
public static unsafe class Log
{
    public static void Debug(string message) => Write(1, message);

    public static void Info(string message) => Write(2, message);

    public static void Warning(string message) => Write(3, message);

    public static void Error(string message) => Write(4, message);

    private static void Write(int level, string message)
    {
        if (Bootstrap.Native.Log == null)
        {
            Console.WriteLine(message);
            return;
        }
        byte[] bytes = Utf8.ToBytes(message);
        fixed (byte* pointer = bytes)
        {
            Bootstrap.Native.Log(level, pointer);
        }
    }
}

/// <summary>When the systems and behaviours of a game run.</summary>
public enum SystemPhase
{
    /// <summary>Once when the game starts, and when a component appears.</summary>
    Start = 0,
    /// <summary>At the fixed update rate, before each physics step.</summary>
    FixedUpdate = 1,
    /// <summary>Once per frame.</summary>
    Update = 2,
    /// <summary>Once per played frame, after animation and physics interpolation, for cameras and visuals.</summary>
    LateUpdate = 3,
}
