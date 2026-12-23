#include "gpu_panel.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <ranges>
#include <tuple>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "../core/asset_label.hpp"
#include "../editor_window.hpp"
#include "star/core/text.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/ui.hpp"

namespace star::editor {
    using graphics::ResourceKind;
    using rendering::PreviewPass;

    constexpr f32 SECONDS_BETWEEN_READINGS = 0.25f;
    constexpr const char* SHEET = "gpu/previews";
    constexpr u32 PICTURE_SIZE = PreviewPass::SHEET_SIZE / 2;
    constexpr u32 TILE_SIZE = 64;
    constexpr u32 TILES_IN_A_ROW = PICTURE_SIZE / TILE_SIZE;
    constexpr u32 TILES = TILES_IN_A_ROW * PreviewPass::SHEET_SIZE / TILE_SIZE;

    struct Tile {
        u32 x;
        u32 y;
    };

    static Tile tile_of(const std::size_t index) {
        const auto slot = static_cast<u32>(index % TILES);
        return {PICTURE_SIZE + slot % TILES_IN_A_ROW * TILE_SIZE, slot / TILES_IN_A_ROW * TILE_SIZE};
    }

    static std::string size_text(const u64 bytes) {
        constexpr f64 kilobyte = 1024.0;
        const auto size = static_cast<f64>(bytes);
        if (size >= kilobyte * kilobyte)
            return fmt::format("{:.1f} MB", size / (kilobyte * kilobyte));
        if (size >= kilobyte)
            return fmt::format("{:.0f} KB", size / kilobyte);
        return fmt::format("{} B", bytes);
    }

    static std::string extent_of(const graphics::ResourceRecord& record) {
        return record.depth > 1 ? fmt::format("{} × {} × {}", record.width, record.height, record.depth)
                                : fmt::format("{} × {}", record.width, record.height);
    }

    static Vector2 part_seen(const graphics::ResourceRecord& record) {
        constexpr auto side = static_cast<f32>(PICTURE_SIZE);
        const auto width = static_cast<f32>(std::max(record.width, 1u));
        const auto height = static_cast<f32>(std::max(record.height, 1u));
        const f32 scale = side / std::max(width, height);
        return {std::max(std::floor(width * scale), 1.0f), std::max(std::floor(height * scale), 1.0f)};
    }

    GpuPanel::GpuPanel(EditorWindow& editor)
        : Panel("GPU", "memory-stick"), m_editor(editor), m_previews(editor.renderer().pass<PreviewPass>()),
          m_shares({{"Textures", "o"}, {"Render targets", "k"}, {"Meshes", "g"}, {"Shaders", "m"}}) {
        constexpr auto side = static_cast<f32>(PreviewPass::SHEET_SIZE);
        m_editor.ui().lend(SHEET, m_previews->sheet(), {side, side});
    }

    bool GpuPanel::Item::has_picture() const {
        if (category == Category::Meshes)
            return mesh.is_valid();
        return category != Category::Shaders && record.depth == 1 && record.is_readable;
    }

    void GpuPanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("total", m_total);
        model.show("shares", m_shares);
        model.show("name", m_name);
        model.show("figures", m_figures);
        model.show("picture", m_picture);
        model.show("picture_width", m_picture_width);
        model.show("has_channels", m_has_channels);
        model.show("channel", m_channel);
        m_rows.show_in(model, "rows");
        model.on("toggle", [this](const int index) {
            auto shares = *m_shares;
            auto& is_on = shares[static_cast<std::size_t>(index)].is_on;
            is_on = !is_on;
            m_shares = std::move(shares);
            show_items();
        });
        model.on("select", [this](const std::string& key) { select(key == m_selected ? "" : key); });
        model.on("capture", [this] { m_editor.capture_frame(); });
        model.on("close", [this] { select(""); });
        model.on("look_at", [this](const int channel) { m_channel = channel; });
    }

    void GpuPanel::update(const f32 delta_time) {
        m_since_read += delta_time;
        if (!is_visible())
            return;
        if (m_since_read >= SECONDS_BETWEEN_READINGS) {
            m_since_read = 0.0f;
            read();
            show_shares();
            show_items();
            show_details();
        } else if (*m_search != m_searched) {
            show_items();
        }
        draw_previews();
    }

    void GpuPanel::read() {
        const auto& resources = m_editor.resources();
        std::map<std::string, Item> meshes;
        m_shown.clear();
        m_items.clear();
        for (const auto& record : m_editor.device().inventory().records() | std::views::values) {
            if (record.kind == ResourceKind::VertexBuffer || record.kind == ResourceKind::IndexBuffer) {
                auto& mesh = meshes[record.name];
                mesh.bytes += record.bytes;
                continue;
            }
            const auto category = record.kind == ResourceKind::Texture  ? Category::Textures
                                  : record.kind == ResourceKind::Target ? Category::Targets
                                                                        : Category::Shaders;
            m_items.push_back({.category = category,
                               .key = fmt::format("{}:{}", static_cast<int>(category), record.id),
                               .record = record,
                               .bytes = record.bytes});
        }
        for (auto& [name, item] : meshes) {
            item.category = Category::Meshes;
            item.key = "mesh:" + name;
            item.record.name = name;
            item.mesh = resources.find<resources::Mesh>(name);
            m_items.push_back(std::move(item));
        }
        std::ranges::sort(m_items, [](const Item& a, const Item& b) {
            return std::tie(b.bytes, a.record.name, a.key) < std::tie(a.bytes, b.record.name, b.key);
        });
    }

    void GpuPanel::show_shares() {
        auto shares = *m_shares;
        Shares bytes{};
        u64 total = 0;
        for (auto& share : shares)
            share.count = 0;
        for (const auto& item : m_items) {
            const auto category = static_cast<std::size_t>(item.category);
            ++shares[category].count;
            bytes[category] += item.bytes;
            total += item.bytes;
        }
        for (std::size_t i = 0; i < shares.size(); ++i) {
            shares[i].size = size_text(bytes[i]);
            shares[i].part = total > 0 ? static_cast<f32>(bytes[i]) / static_cast<f32>(total) * 100.0f : 0.0f;
        }
        m_shares = std::move(shares);
        m_total = size_text(total);
    }

    void GpuPanel::show_items() {
        m_searched = *m_search;
        m_shown.clear();
        for (const auto& item : m_items)
            if ((*m_shares)[static_cast<std::size_t>(item.category)].is_on &&
                contains_ignoring_case(item.record.name, m_searched))
                m_shown.push_back(&item);
        m_rows.set(m_shown.size(), [this](const std::size_t index) { return row_of(index); });
    }

    GpuPanel::Row GpuPanel::row_of(const std::size_t index) const {
        constexpr std::array icons{"image", "layers", "box", "file-code"};
        const auto& item = *m_shown[index];
        const auto category = static_cast<std::size_t>(item.category);
        const auto [x, y] = tile_of(index);
        return {.key = item.key,
                .name = item.record.name.empty() ? "Without a name" : asset_label(item.record.name),
                .path = item.record.name,
                .look = look_of(item),
                .size = size_text(item.bytes),
                .icon = fmt::format("/icons/{}.svg", icons[category]),
                .color = (*m_shares)[category].color,
                .tile = item.has_picture() ? fmt::format("{} {} {} {}", x, y, TILE_SIZE, TILE_SIZE) : "",
                .is_selected = item.key == m_selected};
    }

    std::string GpuPanel::look_of(const Item& item) {
        switch (item.category) {
            case Category::Meshes:
                return "Mesh";
            case Category::Shaders:
                return "Shader";
            default:
                return fmt::format("{}, {}", extent_of(item.record), graphics::name_of(item.record.format));
        }
    }

    std::vector<GpuPanel::Figure> GpuPanel::figures_of(const Item& item) const {
        const auto& record = item.record;
        std::vector<Figure> figures{{"Memory", size_text(item.bytes)}};
        if (item.category == Category::Textures || item.category == Category::Targets) {
            figures.push_back({"Size", extent_of(record)});
            figures.push_back({"Format", std::string{graphics::name_of(record.format)} +
                                             (record.is_srgb ? ", sRGB" : "") +
                                             (record.is_multisampled ? ", multisampled" : "")});
            figures.push_back({"Mip levels", std::to_string(record.mip_levels)});
        }
        if (const auto* mesh = m_editor.resources().get(item.mesh)) {
            figures.push_back({"Vertices", std::to_string(mesh->vertices.size())});
            figures.push_back({"Triangles", std::to_string(mesh->indices.size() / 3)});
            if (!mesh->coarse.levels.empty()) {
                std::string levels;
                for (const auto& level : mesh->coarse.levels)
                    levels += (levels.empty() ? "" : ", ") + std::to_string(level.count / 3);
                figures.push_back({"From afar", levels});
            }
            const auto size = mesh->bounds.half_extents() * 2.0f;
            figures.push_back({"Size", fmt::format("{:.2f} × {:.2f} × {:.2f} m", size.x, size.y, size.z)});
        }
        return figures;
    }

    const GpuPanel::Item* GpuPanel::selected() const {
        const auto it = std::ranges::find(m_items, m_selected, &Item::key);
        return it != m_items.end() ? &*it : nullptr;
    }

    void GpuPanel::select(const std::string& key) {
        m_selected = key;
        m_channel = 0;
        show_items();
        show_details();
    }

    void GpuPanel::show_details() {
        const auto* item = selected();
        m_name = item ? item->record.name : "";
        m_figures = item ? figures_of(*item) : std::vector<Figure>{};
        const bool has_picture = item && item->has_picture();
        m_has_channels = has_picture && item->category != Category::Meshes;
        const Vector2 part = has_picture ? part_seen(item->record) : Vector2::zero();
        const auto side = static_cast<f32>(PICTURE_SIZE);
        m_picture = has_picture
                        ? fmt::format("{} {} {} {}", (side - part.x) * 0.5f, (side - part.y) * 0.5f, part.x, part.y)
                        : "";
        m_picture_width = part.x * 0.5f;
    }

    void GpuPanel::draw_previews() {
        std::vector<rendering::Preview> previews;
        const auto add = [&previews](const Item& item, const Tile& tile, const u32 size, const int channel) {
            if (item.has_picture())
                previews.push_back({.x = tile.x,
                                    .y = tile.y,
                                    .size = size,
                                    .texture = item.record.id,
                                    .channel = static_cast<rendering::PreviewChannel>(channel),
                                    .mesh = item.mesh});
        };
        if (const auto* item = selected())
            add(*item, {0, 0}, PICTURE_SIZE, *m_channel);
        const auto first = static_cast<std::size_t>(std::max(m_rows.first(), 0));
        const auto last = std::min(first + std::min<std::size_t>(m_rows.window(), TILES), m_shown.size());
        for (auto index = first; index < last; ++index)
            add(*m_shown[index], tile_of(index), TILE_SIZE, 0);
        m_previews->show(std::move(previews));
    }
} // namespace star::editor
