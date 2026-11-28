// The reference of the components of the engine, in Markdown: by category of the Add Component window, with the name,
// the description and the fields that window and the inspector show, their kinds and their default values, read from a
// component made with its defaults.
#include "ComponentReference.hpp"

#include "tools/CreationCatalog.hpp"

#include <devex/reflection/Reflection.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/FieldValue.hpp>
#include <devex/scene/Scene.hpp>
#include <devex/serialization/Text.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace devex::bindgen {
namespace {

using reflection::FieldInfo;
using reflection::TypeInfo;
using reflection::ValueKind;
using tools::detail::CreationCategory;
using tools::detail::CreationEntry;

// As the inspector labels a field: spaces for underscores, a capital first.
[[nodiscard]] std::string label(std::string_view identifier)
{
    std::string name(identifier);
    std::ranges::replace(name, '_', ' ');
    if (!name.empty())
    {
        name.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
    }
    return name;
}

// The anchor GitHub gives a heading: lower case, without what is neither a letter, a digit, a space nor a dash.
[[nodiscard]] std::string anchor(std::string_view heading)
{
    std::string result;
    for (const char character : heading)
    {
        const auto byte = static_cast<unsigned char>(character);
        if (std::isalnum(byte) != 0 || character == '-' || character == '_' || byte >= 0x80)
        {
            result += static_cast<char>(std::tolower(byte));
        }
        else if (character == ' ')
        {
            result += '-';
        }
    }
    return result;
}

// Pipes would end a cell of a table.
[[nodiscard]] std::string cell(std::string_view text)
{
    std::string escaped;
    for (const char character : text)
    {
        if (character == '|')
        {
            escaped += '\\';
        }
        escaped += character == '\n' ? ' ' : character;
    }
    return escaped;
}

[[nodiscard]] std::string kindOf(const FieldInfo& field)
{
    std::string kind;
    if (field.kind == ValueKind::Enum)
    {
        kind = "one of ";
        for (std::size_t index = 0; index < field.enumNames.size(); ++index)
        {
            std::format_to(std::back_inserter(kind), "{}`{}`", index == 0 ? "" : ", ", field.enumNames[index]);
        }
    }
    else if (field.kind == ValueKind::AssetId)
    {
        kind = field.assetType.empty() ? std::string("asset") : std::format("asset ({})", field.assetType);
    }
    else
    {
        kind = std::string(reflection::toString(field.kind));
    }
    if (field.color)
    {
        kind += ", color";
    }
    if (field.angle)
    {
        kind += ", angle";
    }
    return field.list != nullptr ? std::format("list of {}", kind) : kind;
}

[[nodiscard]] std::string defaultOf(const FieldInfo& field, const void* component)
{
    void* const address = const_cast<void*>(field.address(component));
    if (field.list != nullptr)
    {
        const std::size_t size = field.list->size(address);
        return size == 0 ? std::string("empty") : std::format("{} elements", size);
    }
    return std::format("`{}`", serialization::formatValue(scene::writeFieldValue(field, address)));
}

void appendComponent(std::string& out, const scene::ComponentType& type, const CreationEntry* entry)
{
    const std::string title = entry != nullptr ? std::format("{} (`{}`)", entry->name, type.name()) : std::format("`{}`", type.name());
    std::format_to(std::back_inserter(out), "### {}\n\n", title);
    if (entry != nullptr && !entry->description.empty())
    {
        std::format_to(std::back_inserter(out), "{}\n\n", entry->description);
    }
    scene::Scene scene;
    const scene::Entity entity = scene.createEntity("Reference");
    const void* const component = type.emplace(scene, entity);
    bool table = false;
    for (const FieldInfo& field : type.type->fields)
    {
        if (field.hidden)
        {
            continue;
        }
        if (!table)
        {
            out += "| Field | Kind | Default |\n| --- | --- | --- |\n";
            table = true;
        }
        if (!field.group.empty())
        {
            std::format_to(std::back_inserter(out), "| **{}** | | |\n", cell(field.group));
        }
        std::format_to(std::back_inserter(out), "| {}{} | {} | {} |\n", cell(label(field.name)), field.runtime ? " (while playing)" : "",
                       cell(kindOf(field)), cell(defaultOf(field, component)));
    }
    out += table ? "\n" : "No field.\n\n";
}

} // namespace

std::string generateComponentReference()
{
    const scene::ComponentRegistry& registry = scene::componentRegistry();
    const std::vector<CreationEntry> catalog = tools::detail::creationCatalog(registry);
    std::string out = "# Components reference\n\n"
                      "<!-- Generated by devex-bindgen --components-reference from the reflection of the engine: do not edit by "
                      "hand. DEVEX_UPDATE_DOCS=1 ctest -R components_reference writes it again. -->\n\n"
                      "The components of the engine, sorted as the **Add Component** window sorts them, with their fields as the "
                      "inspector shows them, what they hold and their default values. In C#, each one has a view of the same name, "
                      "`entity.Get<PointLight>()`, whose properties are its fields: see the [C# API reference](csharp.md).\n\n";

    // The components of the catalog by category, then those the engine adds by itself.
    std::set<std::string_view> documented;
    // In the order of the list on the left of the window, each in the order of the catalog.
    std::map<CreationCategory, std::vector<const CreationEntry*>> categories;
    for (const CreationEntry& entry : catalog)
    {
        const scene::ComponentType* const type = entry.isPreset() ? nullptr : registry.find(entry.component);
        if (type == nullptr || type->layout != nullptr || !documented.insert(type->name()).second)
        {
            continue;
        }
        categories[entry.category].push_back(&entry);
    }
    std::vector<const scene::ComponentType*> others;
    for (const scene::ComponentType& type : registry.types())
    {
        if (type.layout == nullptr && !documented.contains(type.name()))
        {
            others.push_back(&type);
        }
    }
    std::ranges::sort(others, {}, [](const scene::ComponentType* type) { return type->name(); });

    out += "## Contents\n\n";
    for (const auto& [category, entries] : categories)
    {
        const std::string_view name = tools::detail::categoryName(category);
        std::format_to(std::back_inserter(out), "- [{}](#{}):", name, anchor(name));
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const CreationEntry& entry = *entries[index];
            std::format_to(std::back_inserter(out), "{} [{}](#{})", index == 0 ? "" : ",", entry.name,
                           anchor(std::format("{} ({})", entry.name, entry.component)));
        }
        out += "\n";
    }
    if (!others.empty())
    {
        out += "- [Added by the engine](#added-by-the-engine)\n";
    }
    out += "\n";

    for (const auto& [category, entries] : categories)
    {
        std::format_to(std::back_inserter(out), "## {}\n\n", tools::detail::categoryName(category));
        for (const CreationEntry* const entry : entries)
        {
            appendComponent(out, *registry.find(entry->component), entry);
        }
    }
    if (!others.empty())
    {
        out += "## Added by the engine\n\nWhat the engine gives entities itself, or keeps for its own use: the **Add Component** "
               "window does not offer them.\n\n";
        for (const scene::ComponentType* const type : others)
        {
            appendComponent(out, *type, nullptr);
        }
    }
    while (out.ends_with("\n\n"))
    {
        out.pop_back();
    }
    return out;
}

} // namespace devex::bindgen
