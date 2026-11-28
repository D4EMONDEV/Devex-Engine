// The reference of the C# API in Markdown, from Devex.Managed.dll and the documentation comments the build writes beside
// it: what games can call, type by type, with the summary of each member. docs/reference/csharp.md keeps it, and
// DEVEX_UPDATE_DOCS=1 writes it again.
using System.ComponentModel;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml.Linq;

internal static class Reference
{
    private const BindingFlags Declared =
        BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    public static int Check(string assemblyPath, string documentationPath, string referencePath)
    {
        Assembly assembly = Assembly.LoadFrom(Path.GetFullPath(assemblyPath));
        Dictionary<string, XElement> documentation = XDocument.Load(documentationPath)
            .Descendants("member")
            .Where(member => member.Attribute("name") != null)
            .GroupBy(member => member.Attribute("name")!.Value)
            .ToDictionary(group => group.Key, group => group.First());
        string text = Write(assembly, documentation);
        string? existing = File.Exists(referencePath) ? File.ReadAllText(referencePath).Replace("\r\n", "\n") : null;
        if (existing == text)
        {
            return 0;
        }
        if (string.IsNullOrEmpty(Environment.GetEnvironmentVariable("DEVEX_UPDATE_DOCS")))
        {
            Console.Error.WriteLine($"{referencePath} is not the reference of this C# API: DEVEX_UPDATE_DOCS=1 writes it again");
            return 1;
        }
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(referencePath))!);
        File.WriteAllText(referencePath, text);
        Console.WriteLine($"Wrote {referencePath}");
        return 0;
    }

    private static string Write(Assembly assembly, Dictionary<string, XElement> documentation)
    {
        List<Type> types = assembly.GetExportedTypes()
            .Where(type => Shown(type) && type.Namespace != null && !type.Namespace.StartsWith("Devex.Internal", StringComparison.Ordinal))
            .OrderBy(type => type.Namespace, StringComparer.Ordinal)
            .ThenBy(TypeTitle, StringComparer.Ordinal)
            .ToList();
        StringBuilder out_ = new();
        out_.Append("# C# API reference\n\n");
        out_.Append("<!-- Generated from Devex.Managed.dll and its documentation comments by tests/managed/ApiProbe: do not edit by "
                    + "hand. DEVEX_UPDATE_DOCS=1 ctest -R csharp_reference writes it again. -->\n\n");
        out_.Append("What the C# code of a game calls in `Devex.Managed`, type by type. The views of the components written in C++ "
                    + "(`entity.Get<PointLight>()`) are here too, their fields as properties: their values are described in the "
                    + "[components reference](components.md).\n\n");
        out_.Append("## Contents\n\n");
        foreach (IGrouping<string?, Type> space in types.GroupBy(type => type.Namespace))
        {
            out_.Append($"- `{space.Key}`: ");
            out_.Append(string.Join(", ", space.Select(type => $"[{TypeTitle(type)}](#{Anchor(TypeHeading(type))})")));
            out_.Append('\n');
        }
        out_.Append('\n');
        foreach (Type type in types)
        {
            WriteType(out_, type, documentation);
        }
        return out_.ToString().TrimEnd('\n') + "\n";
    }

    private static void WriteType(StringBuilder out_, Type type, Dictionary<string, XElement> documentation)
    {
        out_.Append($"## {TypeHeading(type)}\n\n");
        string declaration = $"{Kind(type)} {TypeTitle(type)}";
        Type? baseType = type.BaseType;
        List<string> bases = [];
        if (baseType != null && baseType != typeof(object) && baseType != typeof(ValueType) && baseType != typeof(Enum)
            && baseType != typeof(MulticastDelegate))
        {
            bases.Add(Name(baseType));
        }
        bases.AddRange(type.GetInterfaces().Where(face => face.IsPublic && (baseType == null || !baseType.GetInterfaces().Contains(face)))
                           .Select(Name).Order(StringComparer.Ordinal));
        out_.Append($"`{declaration}{(bases.Count != 0 ? " : " + string.Join(", ", bases) : "")}` in `{type.Namespace}`\n\n");
        string summary = Summary(documentation, "T:" + XmlName(type));
        if (summary.Length != 0)
        {
            out_.Append(summary).Append("\n\n");
        }
        if (type.IsEnum)
        {
            out_.Append("| Value | Description |\n| --- | --- |\n");
            foreach (FieldInfo value in type.GetFields(BindingFlags.Public | BindingFlags.Static))
            {
                out_.Append($"| `{value.Name}` | {Cell(Summary(documentation, $"F:{XmlName(type)}.{value.Name}"))} |\n");
            }
            out_.Append('\n');
            return;
        }
        if (typeof(Delegate).IsAssignableFrom(type))
        {
            MethodInfo invoke = type.GetMethod("Invoke")!;
            out_.Append($"`{Name(invoke.ReturnType)} {TypeTitle(type)}({Parameters(invoke)})`\n\n");
            return;
        }
        // A view of a component written in C++ shows its fields, not how the engine reaches it.
        bool view = type.GetInterfaces().Any(face => face.IsGenericType && face.GetGenericTypeDefinition().Name == "IComponentView`1");
        List<(string Signature, string Summary)> members = [];
        foreach (MemberInfo member in type.GetMembers(Declared).Where(Listed))
        {
            if (view && member.Name is "At" or "LayoutHash" or "TypeName")
            {
                continue;
            }
            string description = Summary(documentation, MemberId(member));
            // The compiler gives the constructor of a record the summary of its type.
            if (member is ConstructorInfo && description == summary)
            {
                description = "";
            }
            members.Add((Signature(member), description));
        }
        if (members.Count == 0)
        {
            return;
        }
        out_.Append("| Member | Description |\n| --- | --- |\n");
        foreach ((string signature, string description) in members.OrderBy(member => Order(member.Signature)).ThenBy(member => member.Signature, StringComparer.Ordinal))
        {
            out_.Append($"| `{Cell(signature)}` | {Cell(description)} |\n");
        }
        out_.Append('\n');
    }

    // Constructors first, then the rest by name, whatever comes before it.
    private static string Order(string signature) => signature.StartsWith("new ", StringComparison.Ordinal)
        ? "\0" + signature
        : Regex.Match(signature, @"(\w+)(<[^(]*>)?\s*(\(|\{|$)").Groups[1].Value;

    private static bool Shown(MemberInfo member) =>
        member.GetCustomAttribute<EditorBrowsableAttribute>()?.State != EditorBrowsableState.Never
        && member.GetCustomAttribute<CompilerGeneratedAttribute>() == null;

    private static bool Visible(MethodBase? method) => method != null && (method.IsPublic || method.IsFamily || method.IsFamilyOrAssembly);

    private static bool Listed(MemberInfo member) => Shown(member) && member switch
    {
        ConstructorInfo constructor => Visible(constructor) && !constructor.IsStatic,
        MethodInfo method => Visible(method) && (!method.IsSpecialName || method.Name.StartsWith("op_", StringComparison.Ordinal)),
        FieldInfo field => !field.IsSpecialName && (field.IsPublic || field.IsFamily || field.IsFamilyOrAssembly),
        PropertyInfo property => Visible(property.GetMethod) || Visible(property.SetMethod),
        EventInfo @event => Visible(@event.AddMethod),
        _ => false,
    };

    private static string Kind(Type type) =>
        type.IsEnum ? "enum"
        : type.IsInterface ? "interface"
        : typeof(Delegate).IsAssignableFrom(type) ? "delegate"
        : type.IsValueType ? (type.IsByRefLike ? "ref struct" : "struct")
        : type.IsAbstract && type.IsSealed ? "static class"
        : type.IsAbstract ? "abstract class"
        : "class";

    private static string TypeTitle(Type type)
    {
        string name = type.IsNested ? TypeTitle(type.DeclaringType!) + "." + Plain(type.Name) : Plain(type.Name);
        return type.IsGenericTypeDefinition
            ? name + "<" + string.Join(", ", type.GetGenericArguments().Skip(type.IsNested ? type.DeclaringType!.GetGenericArguments().Length : 0).Select(argument => argument.Name)) + ">"
            : name;
    }

    private static string TypeHeading(Type type) => TypeTitle(type).Replace("<", "&lt;").Replace(">", "&gt;");

    // The anchor GitHub gives a heading: lower case, without what is neither a letter, a digit, a space nor a dash.
    private static string Anchor(string heading)
    {
        string text = heading.Replace("&lt;", "").Replace("&gt;", "");
        StringBuilder anchor = new();
        foreach (char character in text.ToLowerInvariant())
        {
            if (char.IsLetterOrDigit(character) || character is '-' or '_')
            {
                anchor.Append(character);
            }
            else if (character == ' ')
            {
                anchor.Append('-');
            }
        }
        return anchor.ToString();
    }

    private static string Plain(string name)
    {
        int tick = name.IndexOf('`');
        return tick < 0 ? name : name[..tick];
    }

    // As C# writes a type: its keyword, without its namespace, with its arguments.
    private static string Name(Type type)
    {
        if (type.IsByRef)
        {
            return Name(type.GetElementType()!);
        }
        if (type.IsPointer)
        {
            return Name(type.GetElementType()!) + "*";
        }
        if (type.IsArray)
        {
            return Name(type.GetElementType()!) + "[" + new string(',', type.GetArrayRank() - 1) + "]";
        }
        if (type.IsGenericParameter)
        {
            return type.Name;
        }
        if (Nullable.GetUnderlyingType(type) is { } underlying)
        {
            return Name(underlying) + "?";
        }
        string? keyword = Type.GetTypeCode(type) switch
        {
            TypeCode.Boolean => "bool",
            TypeCode.Byte => "byte",
            TypeCode.SByte => "sbyte",
            TypeCode.Char => "char",
            TypeCode.Int16 => "short",
            TypeCode.UInt16 => "ushort",
            TypeCode.Int32 => "int",
            TypeCode.UInt32 => "uint",
            TypeCode.Int64 => "long",
            TypeCode.UInt64 => "ulong",
            TypeCode.Single => "float",
            TypeCode.Double => "double",
            TypeCode.Decimal => "decimal",
            TypeCode.String => "string",
            _ => null,
        };
        if (type.IsEnum)
        {
            keyword = null;
        }
        if (keyword != null)
        {
            return keyword;
        }
        if (type == typeof(void))
        {
            return "void";
        }
        if (type == typeof(object))
        {
            return "object";
        }
        if (type == typeof(nint))
        {
            return "nint";
        }
        if (type == typeof(nuint))
        {
            return "nuint";
        }
        if (type.IsGenericType && type.FullName?.StartsWith("System.ValueTuple`", StringComparison.Ordinal) == true)
        {
            return "(" + string.Join(", ", type.GetGenericArguments().Select(Name)) + ")";
        }
        string name = type.IsNested ? Name(type.DeclaringType!) + "." + Plain(type.Name) : Plain(type.Name);
        if (type.IsGenericType)
        {
            IEnumerable<Type> arguments = type.GetGenericArguments().Skip(type.IsNested ? type.DeclaringType!.GetGenericArguments().Length : 0);
            name += "<" + string.Join(", ", arguments.Select(Name)) + ">";
        }
        return name;
    }

    private static string Parameters(MethodBase method)
    {
        bool extension = method.IsDefined(typeof(ExtensionAttribute), false);
        return string.Join(", ", method.GetParameters().Select((parameter, index) =>
        {
            string modifier = parameter.ParameterType.IsByRef
                ? (parameter.IsOut ? "out " : parameter.IsIn ? "in " : "ref ")
                : parameter.IsDefined(typeof(ParamArrayAttribute), false) ? "params " : "";
            string self = extension && index == 0 ? "this " : "";
            string value = parameter.HasDefaultValue ? " = " + DefaultValue(parameter.DefaultValue) : "";
            return $"{self}{modifier}{Name(parameter.ParameterType)} {parameter.Name}{value}";
        }));
    }

    private static string DefaultValue(object? value) => value switch
    {
        null => "null",
        string text => $"\"{text}\"",
        bool flag => flag ? "true" : "false",
        float number => number.ToString(System.Globalization.CultureInfo.InvariantCulture) + "f",
        double number => number.ToString(System.Globalization.CultureInfo.InvariantCulture),
        _ => Convert.ToString(value, System.Globalization.CultureInfo.InvariantCulture) ?? "",
    };

    private static string Signature(MemberInfo member)
    {
        switch (member)
        {
            case ConstructorInfo constructor:
                return $"new {Plain(constructor.DeclaringType!.Name)}({Parameters(constructor)})";
            case MethodInfo method:
            {
                string prefix = (method.IsStatic ? "static " : "") + (method.IsAbstract && !method.DeclaringType!.IsInterface ? "abstract " : method.IsVirtual && !method.IsFinal && !method.DeclaringType!.IsInterface && method.GetBaseDefinition() == method ? "virtual " : method.GetBaseDefinition() != method ? "override " : "");
                string generic = method.IsGenericMethodDefinition ? "<" + string.Join(", ", method.GetGenericArguments().Select(argument => argument.Name)) + ">" : "";
                return $"{prefix}{Name(method.ReturnType)} {method.Name}{generic}({Parameters(method)})";
            }
            case PropertyInfo property:
            {
                MethodInfo accessor = (property.GetMethod ?? property.SetMethod)!;
                string prefix = accessor.IsStatic ? "static " : "";
                List<string> accessors = [];
                if (Visible(property.GetMethod))
                {
                    accessors.Add("get;");
                }
                if (Visible(property.SetMethod))
                {
                    bool init = property.SetMethod!.ReturnParameter.GetRequiredCustomModifiers().Contains(typeof(IsExternalInit));
                    accessors.Add(init ? "init;" : "set;");
                }
                ParameterInfo[] index = property.GetIndexParameters();
                string name = index.Length != 0 ? $"this[{string.Join(", ", index.Select(parameter => $"{Name(parameter.ParameterType)} {parameter.Name}"))}]" : property.Name;
                string byRef = property.PropertyType.IsByRef ? "ref " : "";
                return $"{prefix}{byRef}{Name(property.PropertyType)} {name} {{ {string.Join(" ", accessors)} }}";
            }
            case FieldInfo field:
            {
                string prefix = field.IsLiteral ? "const " : (field.IsStatic ? "static " : "") + (field.IsInitOnly ? "readonly " : "");
                string value = field.IsLiteral ? " = " + DefaultValue(field.GetRawConstantValue()) : "";
                return $"{prefix}{Name(field.FieldType)} {field.Name}{value}";
            }
            case EventInfo @event:
                return $"{(@event.AddMethod!.IsStatic ? "static " : "")}event {Name(@event.EventHandlerType!)} {@event.Name}";
        }
        return member.Name;
    }

    // The name the documentation comments give a type: its full name, the arguments of a constructed one in braces.
    private static string XmlName(Type type)
    {
        if (type.IsGenericParameter)
        {
            return (type.DeclaringMethod != null ? "``" : "`") + type.GenericParameterPosition;
        }
        if (type.IsByRef)
        {
            return XmlName(type.GetElementType()!) + "@";
        }
        if (type.IsPointer)
        {
            return XmlName(type.GetElementType()!) + "*";
        }
        if (type.IsArray)
        {
            return XmlName(type.GetElementType()!) + (type.GetArrayRank() == 1 ? "[]" : "[" + string.Join(",", Enumerable.Repeat("0:", type.GetArrayRank())) + "]");
        }
        if (type.IsConstructedGenericType)
        {
            Type definition = type.GetGenericTypeDefinition();
            string name = XmlName(definition);
            name = name[..name.LastIndexOf('`')];
            return name + "{" + string.Join(",", type.GetGenericArguments().Select(XmlName)) + "}";
        }
        string full = type.IsNested ? XmlName(type.DeclaringType!) + "." + type.Name : (type.Namespace != null ? type.Namespace + "." : "") + type.Name;
        return full;
    }

    private static string MemberId(MemberInfo member)
    {
        string owner = XmlName(member.DeclaringType!);
        string Arguments(ParameterInfo[] parameters) =>
            parameters.Length == 0 ? "" : "(" + string.Join(",", parameters.Select(parameter => XmlName(parameter.ParameterType))) + ")";
        return member switch
        {
            ConstructorInfo constructor => $"M:{owner}.#ctor{Arguments(constructor.GetParameters())}",
            MethodInfo method => $"M:{owner}.{method.Name}"
                                 + (method.IsGenericMethodDefinition ? "``" + method.GetGenericArguments().Length : "")
                                 + Arguments(method.GetParameters())
                                 + (method.Name is "op_Implicit" or "op_Explicit" ? "~" + XmlName(method.ReturnType) : ""),
            PropertyInfo property => $"P:{owner}.{property.Name}{Arguments(property.GetIndexParameters())}",
            FieldInfo field => $"F:{owner}.{field.Name}",
            EventInfo @event => $"E:{owner}.{@event.Name}",
            _ => "",
        };
    }

    // The summary of a member, in Markdown: code in backquotes, references by their short name.
    private static string Summary(Dictionary<string, XElement> documentation, string id)
    {
        if (!documentation.TryGetValue(id, out XElement? member) || member.Element("summary") is not { } summary)
        {
            return "";
        }
        StringBuilder text = new();
        foreach (XNode node in summary.Nodes())
        {
            Append(text, node);
        }
        return Regex.Replace(text.ToString(), @"\s+", " ").Trim();
    }

    private static void Append(StringBuilder text, XNode node)
    {
        switch (node)
        {
            case XText plain:
                text.Append(plain.Value);
                break;
            case XElement { Name.LocalName: "c" } code:
                text.Append('`').Append(code.Value).Append('`');
                break;
            case XElement { Name.LocalName: "see" or "seealso" } see:
            {
                string reference = see.Attribute("cref")?.Value ?? see.Attribute("langword")?.Value ?? see.Value;
                string shown = see.Value.Length != 0 ? see.Value : ShortName(reference);
                text.Append('`').Append(shown).Append('`');
                break;
            }
            case XElement { Name.LocalName: "paramref" or "typeparamref" } parameter:
                text.Append('`').Append(parameter.Attribute("name")?.Value).Append('`');
                break;
            case XElement element:
                foreach (XNode child in element.Nodes())
                {
                    Append(text, child);
                }
                text.Append(' ');
                break;
        }
    }

    private static string ShortName(string reference)
    {
        string name = reference.Length > 2 && reference[1] == ':' ? reference[2..] : reference;
        int arguments = name.IndexOf('(');
        if (arguments >= 0)
        {
            name = name[..arguments];
        }
        string[] parts = name.Split('.');
        string last = parts[^1].Replace("#ctor", parts.Length > 1 ? parts[^2] : "new");
        bool member = reference.StartsWith("M:", StringComparison.Ordinal) || reference.StartsWith("P:", StringComparison.Ordinal)
                      || reference.StartsWith("F:", StringComparison.Ordinal) || reference.StartsWith("E:", StringComparison.Ordinal);
        string result = member && parts.Length > 1 ? parts[^2] + "." + last : last;
        return Regex.Replace(result, @"`+\d+", "");
    }

    private static string Cell(string text) => text.Replace("|", "\\|").Replace("\n", " ");
}
