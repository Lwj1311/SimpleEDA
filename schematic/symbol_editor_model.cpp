#include "symbol_editor_model.h"

#include <algorithm>
#include <utility>

using eda::core::SectionSuffixStyle;
using eda::core::SymbolClass;
using eda::core::SymbolDefinition;
using eda::core::SymbolLibrary;
using eda::core::SymbolSection;

SYMBOL_EDITOR_MODEL::SYMBOL_EDITOR_MODEL(QObject* parent)
    : QObject(parent)
{
}

SYMBOL_EDITOR_MODEL::SectionSlot
SYMBOL_EDITOR_MODEL::make_section_slot(const SymbolSection& section)
{
    SectionSlot slot;
    slot.name = QString::fromStdString(section.name);
    slot.editor = std::make_unique<EditorController>();
    slot.editor->load_from_document(eda::core::section_to_document(section));
    connect(slot.editor.get(), &EditorController::dirty_changed, this,
            [this] { emit dirty_changed(); });
    return slot;
}

void SYMBOL_EDITOR_MODEL::load_library(const SymbolLibrary& library)
{
    m_symbols.clear();
    m_symbols.reserve(library.symbols.size());

    for (const SymbolDefinition& definition : library.symbols) {
        SymbolSlot symbol;
        symbol.definition = definition;
        symbol.sections.reserve(definition.sections.size());
        for (const SymbolSection& section : definition.sections) {
            symbol.sections.push_back(make_section_slot(section));
        }
        if (symbol.sections.empty()) {
            // 空库条目也保证至少一个可编辑单元，避免树里出现无节点的符号。
            symbol.sections.push_back(make_section_slot(SymbolSection{}));
        }
        m_symbols.push_back(std::move(symbol));
    }

    m_structure_dirty = false;
    emit structure_changed();
    emit dirty_changed();
}

SymbolLibrary SYMBOL_EDITOR_MODEL::to_library() const
{
    SymbolLibrary library;
    library.symbols.reserve(m_symbols.size());
    for (const SymbolSlot& symbol : m_symbols) {
        SymbolDefinition definition = symbol.definition;
        definition.sections.clear();
        definition.sections.reserve(symbol.sections.size());
        for (const SectionSlot& section : symbol.sections) {
            SymbolSection converted =
                eda::core::section_from_document(section.editor->document());
            converted.name = section.name.toStdString();
            definition.sections.push_back(std::move(converted));
        }
        library.symbols.push_back(std::move(definition));
    }
    return library;
}

int SYMBOL_EDITOR_MODEL::symbol_count() const
{
    return static_cast<int>(m_symbols.size());
}

const SymbolDefinition& SYMBOL_EDITOR_MODEL::definition(int symbol_index) const
{
    return m_symbols.at(static_cast<std::size_t>(symbol_index)).definition;
}

void SYMBOL_EDITOR_MODEL::set_definition(int symbol_index, SymbolDefinition definition)
{
    auto& symbol = m_symbols.at(static_cast<std::size_t>(symbol_index));
    symbol.definition = std::move(definition);
    mark_structure_changed();
}

int SYMBOL_EDITOR_MODEL::section_count(int symbol_index) const
{
    return static_cast<int>(m_symbols.at(static_cast<std::size_t>(symbol_index)).sections.size());
}

QString SYMBOL_EDITOR_MODEL::section_name(int symbol_index, int section_index) const
{
    return m_symbols.at(static_cast<std::size_t>(symbol_index))
        .sections.at(static_cast<std::size_t>(section_index))
        .name;
}

EditorController& SYMBOL_EDITOR_MODEL::section_editor(int symbol_index, int section_index)
{
    return *m_symbols.at(static_cast<std::size_t>(symbol_index))
                .sections.at(static_cast<std::size_t>(section_index))
                .editor;
}

std::vector<int> SYMBOL_EDITOR_MODEL::symbols_of_class(SymbolClass symbol_class) const
{
    std::vector<int> result;
    for (std::size_t index = 0; index < m_symbols.size(); ++index) {
        if (m_symbols[index].definition.symbol_class == symbol_class) {
            result.push_back(static_cast<int>(index));
        }
    }
    return result;
}

QString SYMBOL_EDITOR_MODEL::next_section_name(int symbol_index) const
{
    const SymbolSlot& symbol = m_symbols.at(static_cast<std::size_t>(symbol_index));
    const SectionSuffixStyle style = symbol.definition.suffix_style;
    for (int counter = 0; counter < 1000; ++counter) {
        const QString candidate =
            style == SectionSuffixStyle::Number ? QString::number(counter + 1)
                                                : QString(QChar('A' + counter % 26));
        const bool taken = std::any_of(symbol.sections.begin(), symbol.sections.end(),
                                       [&candidate](const SectionSlot& slot) {
                                           return slot.name == candidate;
                                       });
        if (!taken) {
            return candidate;
        }
    }
    return QStringLiteral("?");
}

int SYMBOL_EDITOR_MODEL::add_symbol(SymbolDefinition definition)
{
    SymbolSlot symbol;
    symbol.definition = std::move(definition);
    if (!symbol.definition.sections.empty()) {
        for (const SymbolSection& section : symbol.definition.sections) {
            symbol.sections.push_back(make_section_slot(section));
        }
        symbol.definition.sections.clear();
    } else {
        symbol.sections.push_back(make_section_slot(SymbolSection{}));
    }

    m_symbols.push_back(std::move(symbol));
    mark_structure_changed();
    return static_cast<int>(m_symbols.size()) - 1;
}

void SYMBOL_EDITOR_MODEL::add_section(int symbol_index, int copy_from)
{
    auto& symbol = m_symbols.at(static_cast<std::size_t>(symbol_index));
    SymbolSection source;
    if (copy_from >= 0 && copy_from < static_cast<int>(symbol.sections.size())) {
        source = eda::core::section_from_document(
            symbol.sections[static_cast<std::size_t>(copy_from)].editor->document());
    }

    SectionSlot slot = make_section_slot(source);
    slot.name = next_section_name(symbol_index);
    symbol.sections.push_back(std::move(slot));
    mark_structure_changed();
}

bool SYMBOL_EDITOR_MODEL::remove_section(int symbol_index, int section_index)
{
    auto& symbol = m_symbols.at(static_cast<std::size_t>(symbol_index));
    if (symbol.sections.size() <= 1 || section_index < 0 ||
        section_index >= static_cast<int>(symbol.sections.size())) {
        return false;
    }
    symbol.sections.erase(symbol.sections.begin() + section_index);
    mark_structure_changed();
    return true;
}

void SYMBOL_EDITOR_MODEL::remove_symbol(int symbol_index)
{
    if (symbol_index < 0 || symbol_index >= static_cast<int>(m_symbols.size())) {
        return;
    }
    m_symbols.erase(m_symbols.begin() + symbol_index);
    mark_structure_changed();
}

bool SYMBOL_EDITOR_MODEL::is_dirty() const
{
    if (m_structure_dirty) {
        return true;
    }
    for (const SymbolSlot& symbol : m_symbols) {
        for (const SectionSlot& section : symbol.sections) {
            if (section.editor->is_dirty()) {
                return true;
            }
        }
    }
    return false;
}

void SYMBOL_EDITOR_MODEL::mark_saved()
{
    m_structure_dirty = false;
    for (SymbolSlot& symbol : m_symbols) {
        for (SectionSlot& section : symbol.sections) {
            section.editor->mark_saved();
        }
    }
    emit dirty_changed();
}

void SYMBOL_EDITOR_MODEL::mark_structure_changed()
{
    m_structure_dirty = true;
    emit structure_changed();
    emit dirty_changed();
}