using System.ComponentModel;
using System.Runtime.InteropServices;

namespace Devex.Internal;

/// <summary>What generated views call. Not meant for game code.</summary>
[EditorBrowsable(EditorBrowsableState.Never)]
public static unsafe class ViewSupport
{
    /// <summary>The index of the component type in the running engine, checked against the view's layout.</summary>
    public static nuint IndexOf<T>() where T : IComponentView<T>, allows ref struct => ViewIndex<T>.Get();

    /// <summary>Where the fields of the component type are in the running engine, in the order of its reflection.</summary>
    public static int* OffsetsOf<T>() where T : IComponentView<T>, allows ref struct
    {
        ViewIndex<T>.Get();
        return ViewIndex<T>.Offsets;
    }

    public static string ReadString(void* address) => Utf8.ToString(Bootstrap.Native.ReadString(address)) ?? string.Empty;

    public static void WriteString(void* address, string? value)
    {
        using var text = new Utf8Buffer(value ?? string.Empty);
        Bootstrap.Native.WriteString(address, text.Pointer);
    }

    public static Entity ReadEntity(void* address) => Bootstrap.Native.ResolveEntity(Scene.Current.Pointer, (Uuid*)address);

    public static void WriteEntity(void* address, Entity entity)
        => Bootstrap.Native.EntityUuid(Scene.Current.Pointer, entity, (Uuid*)address);

    internal static void* CheckedElement(nuint type, int field, void* component, int index)
    {
        int count = (int)Bootstrap.Native.ListSize(type, field, component);
        if ((uint)index >= (uint)count)
        {
            throw new ArgumentOutOfRangeException(nameof(index), $"index {index} is outside a list of {count} elements");
        }
        return Bootstrap.Native.ListElement(type, field, component, (nuint)index);
    }

    internal static void CheckInsert(int index, int count)
    {
        if ((uint)index > (uint)count)
        {
            throw new ArgumentOutOfRangeException(nameof(index), $"cannot insert at {index} in a list of {count} elements");
        }
    }
}

// The index of a view's type, found by name and checked against the view's fields whenever the
// registry of the engine changes, as when the game's C++ code reloads, with where those fields are:
// a compiler and a processor lay them out their own way, so views read them from the running engine.
internal static unsafe class ViewIndex<T> where T : IComponentView<T>, allows ref struct
{
    private static ulong _generation = ulong.MaxValue;
    private static nuint _index;

    // Replaced when the registry changes, which happens between the calls into C#: a view, a ref struct, never outlives
    // the call that got it.
    public static int* Offsets;

    public static nuint Get()
    {
        ulong generation = Bootstrap.Native.RegistryGeneration();
        if (generation == _generation)
        {
            return _index;
        }
        long index;
        using (var name = new Utf8Buffer(T.TypeName))
        {
            index = Bootstrap.Native.ComponentIndex(name.Pointer);
        }
        if (index < 0)
        {
            throw new InvalidOperationException($"{T.TypeName} is not a component of the engine or of the game's C++ code");
        }
        if (Bootstrap.Native.ComponentLayoutHash((nuint)index) != T.LayoutHash)
        {
            throw new InvalidOperationException(
                $"{T.TypeName} changed in C++ since the C# code was built: it is being built again");
        }
        int count = Bootstrap.Native.ComponentFieldOffsets((nuint)index, null, 0);
        int* offsets = (int*)NativeMemory.Alloc((nuint)Math.Max(count, 1), sizeof(int));
        Bootstrap.Native.ComponentFieldOffsets((nuint)index, offsets, count);
        NativeMemory.Free(Offsets);
        Offsets = offsets;
        _index = (nuint)index;
        _generation = generation;
        return _index;
    }
}
