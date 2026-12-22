#include "star/ui/model.hpp"

#include <RmlUi/Core/Context.h>

namespace star::ui {
    Model::Model(Rml::Context& context, std::string name, KnownTypes& known_types)
        : m_context(context), m_name(std::move(name)), m_known_types(known_types),
          m_constructor(context.CreateDataModel(m_name)) {}

    Model::~Model() {
        m_context.RemoveDataModel(m_name);
    }

    void Model::changed(const std::string& name) {
        m_constructor.GetModelHandle().DirtyVariable(name);
    }

    void Model::changed() {
        m_constructor.GetModelHandle().DirtyAllVariables();
    }

    bool Model::is_new(const std::type_index type) {
        return m_known_types.insert(type).second;
    }
} // namespace star::ui
