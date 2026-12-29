#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include "gen.hpp"
#include "style.hpp"
#include "depth.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    using gen::BUILD_LAYER;
    using gen::DECO_LAYER;

    void commit(LevelEditorLayer* editor, gen::Out const& out) {
        if (out.count) editor->createObjectsFromString(out.data, false, false);
        Notification::create(fmt::format("Added {} objects", out.count), NotificationIcon::Success)->show();
    }

    unsigned seedSetting() {
        return static_cast<unsigned>(Mod::get()->getSettingValue<int64_t>("seed"));
    }

    void removeLayer(LevelEditorLayer* editor, int layer) {
        std::vector<GameObject*> doomed;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (obj->m_editorLayer == layer) doomed.push_back(obj);
        }
        for (auto obj : doomed) editor->removeObject(obj, false);
    }

    bool isMode(int id) {
        return id == 12 || id == 13 || id == 47 || id == 111 || id == 660 || id == 745 || id == 1331;
    }

    // Spike floors and ceilings that stay clear of the route implied by your objects.
    void buildAroundLayout(LevelEditorLayer* editor) {
        removeLayer(editor, BUILD_LAYER);
        std::vector<CCPoint> points;
        std::map<float, int> modes;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (obj->m_editorLayer == DECO_LAYER) continue;
            points.push_back(obj->getPosition());
            if (isMode(obj->m_objectID)) modes[obj->getPositionX()] = obj->m_objectID;
        }
        if (points.size() < 2) {
            Notification::create("Place a layout first", NotificationIcon::Warning)->show();
            return;
        }
        std::sort(points.begin(), points.end(), [](CCPoint a, CCPoint b) { return a.x < b.x; });
        auto modeAt = [&](float x) {
            auto it = modes.upper_bound(x);
            return it == modes.begin() ? 12 : std::prev(it)->second;
        };
        float const gap = static_cast<float>(Mod::get()->getSettingValue<int64_t>("gap"));
        gen::Out out;
        for (float x = 315.f; x < points.back().x; x += 30.f) {
            // Ball and spider depend on surfaces, so leave them alone.
            bool skip = false;
            for (float dx : {-180.f, 0.f, 180.f}) {
                int mode = modeAt(x + dx);
                if (mode == 47 || mode == 1331) skip = true;
            }
            if (skip) continue;

            auto first = std::lower_bound(points.begin(), points.end(), x - 165.f,
                [](CCPoint p, float v) { return p.x < v; });
            float lo = 100000.f, hi = -100000.f;
            for (auto it = first; it != points.end() && it->x <= x + 225.f; ++it) {
                lo = std::min(lo, it->y);
                hi = std::max(hi, it->y);
            }
            auto next = std::lower_bound(points.begin(), points.end(), x,
                [](CCPoint p, float v) { return p.x < v; });
            if (next != points.begin() && next != points.end()) {
                auto prev = std::prev(next);
                float t = (x - prev->x) / std::max(next->x - prev->x, 1.f);
                float y = prev->y + (next->y - prev->y) * t;
                lo = std::min(lo, y);
                hi = std::max(hi, y);
            }
            if (hi < lo) continue;

            float top = std::ceil((hi + gap) / 30.f) * 30.f;
            float bottom = std::floor((lo - gap) / 30.f) * 30.f;
            out.obj(8, x, top + 15.f, ",6,180");
            out.obj(1, x, top + 45.f);
            if (bottom >= 30.f) {
                out.obj(1, x, bottom - 45.f);
                out.obj(8, x, bottom - 15.f);
            } else if (bottom >= 0.f) {
                out.obj(8, x, 15.f);
            }
        }
        commit(editor, out);
    }

    void addDeco(LevelEditorLayer* editor, std::string const& prompt) {
        removeLayer(editor, DECO_LAYER);
        std::set<std::pair<int, int>> blocks;
        float end = 0.f;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            end = std::max(end, obj->getPositionX());
            if (obj->m_objectID == 1) {
                blocks.insert({static_cast<int>(std::lround(obj->getPositionX())),
                               static_cast<int>(std::lround(obj->getPositionY()))});
            }
        }
        gen::Out out;
        gen::decorate(out, blocks, 15.f, end, gen::pickDecos(prompt, seedSetting()), seedSetting());
        commit(editor, out);
    }

    void makeLevel(LevelEditorLayer* editor, std::string const& prompt, int difficulty, bool withDeco = true) {
        removeLayer(editor, BUILD_LAYER);
        removeLayer(editor, DECO_LAYER);
        float start = 0.f;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            start = std::max(start, obj->getPositionX() + 30.f);
        }
        start = std::ceil(start / 30.f) * 30.f;
        gen::Out out;
        std::set<std::pair<int, int>> blocks;
        gen::level(out, blocks, prompt, difficulty, start, seedSetting());
        float end = start;
        for (auto const& b : blocks) end = std::max(end, static_cast<float>(b.first));
        if (withDeco) gen::decorate(out, blocks, start, end, gen::pickDecos(prompt, seedSetting()), seedSetting());
        commit(editor, out);
    }
    bool isBlock(GameObject* o) {
        return o->m_objectType == GameObjectType::Solid || o->m_objectType == GameObjectType::Slope;
    }

    style::Block blockOf(GameObject* o) {
        std::string kind = "b";
        auto rect = o->getObjectRect();
        if (o->m_objectType == GameObjectType::Slope) {
            kind = fmt::format("p{}_{}{}_{}", static_cast<int>(std::lround(o->getRotation())),
                o->isFlipX() ? 1 : 0, o->isFlipY() ? 1 : 0,
                static_cast<int>(std::lround(rect.size.width)));
        } else if (rect.size.width < 20.f && rect.size.height < 20.f) {
            kind = "s";
        }
        return {o->getPositionX(), o->getPositionY(), kind};
    }

    std::vector<std::string> savedNames() {
        std::vector<std::string> names;
        std::stringstream in(Mod::get()->getSavedValue<std::string>("names"));
        std::string line;
        while (std::getline(in, line)) if (!line.empty()) names.push_back(line);
        return names;
    }

    void storeNames(std::vector<std::string> const& names) {
        std::string all;
        for (auto const& n : names) all += n + "\n";
        Mod::get()->setSavedValue<std::string>("names", all);
    }

    void note(char const* text, NotificationIcon icon) {
        Notification::create(text, icon)->show();
    }

    // Colour lines look like "#id r g b blend".
    std::string colorsOf(LevelEditorLayer* editor, std::vector<style::Item> const& decos) {
        std::set<int> ids;
        for (auto const& d : decos) {
            std::stringstream in(d.data);
            std::string k, v;
            while (std::getline(in, k, ',') && std::getline(in, v, ','))
                if (k == "21" || k == "22") ids.insert(std::atoi(v.c_str()));
        }
        std::string out;
        for (int id : ids) {
            if (id < 1 || id > 999) continue;
            auto c = editor->m_levelSettings->m_effectManager->getColorAction(id);
            if (!c) continue;
            out += fmt::format("#{} {} {} {} {}\n", id, static_cast<int>(c->m_fromColor.r),
                static_cast<int>(c->m_fromColor.g), static_cast<int>(c->m_fromColor.b), c->m_blending ? 1 : 0);
        }
        return out;
    }

    void applyColors(LevelEditorLayer* editor, std::string const& saved) {
        std::stringstream in(saved);
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] != '#') continue;
            std::stringstream row(line.substr(1));
            int id = 0, r = 0, g = 0, b = 0, blend = 0;
            row >> id >> r >> g >> b >> blend;
            auto c = editor->m_levelSettings->m_effectManager->getColorAction(id);
            if (!c) continue;
            ccColor3B color{static_cast<GLubyte>(r), static_cast<GLubyte>(g), static_cast<GLubyte>(b)};
            c->m_color = color;
            c->m_fromColor = color;
            c->m_blending = blend != 0;
        }
    }

    void saveStyle(LevelEditorLayer* editor, std::string const& name) {
        if (name.empty()) return note("Type a name first", NotificationIcon::Warning);
        std::vector<style::Block> blocks;
        std::vector<style::Item> decos;
        if (auto selected = editor->m_editorUI->getSelectedObjects()) {
            for (auto obj : CCArrayExt<GameObject*>(selected)) {
                if (isBlock(obj)) blocks.push_back(blockOf(obj));
                else decos.push_back({obj->getPositionX(), obj->getPositionY(),
                                      std::string(obj->getSaveString(editor))});
            }
        }
        auto saved = style::learn(blocks, decos);
        if (saved.empty()) return note("Select decorated blocks first", NotificationIcon::Warning);
        Mod::get()->setSavedValue<std::string>("style-" + name, colorsOf(editor, decos) + saved);
        auto names = savedNames();
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
        storeNames(names);
        note("Style saved", NotificationIcon::Success);
    }

    void deleteStyle(std::string const& name) {
        auto names = savedNames();
        auto it = std::find(names.begin(), names.end(), name);
        if (it == names.end()) return note("Only saved styles can be deleted", NotificationIcon::Warning);
        names.erase(it);
        storeNames(names);
        Mod::get()->setSavedValue<std::string>("style-" + name, "");
        note("Style deleted", NotificationIcon::Success);
    }

    void applyStyle(LevelEditorLayer* editor, std::string const& name) {
        auto saved = name == "Tech" ? style::builtin(0) : name == "Hell" ? style::builtin(1)
            : name == "Modern" ? style::builtin(2) : Mod::get()->getSavedValue<std::string>("style-" + name);
        if (saved.empty()) return note("No style with that name", NotificationIcon::Warning);
        std::vector<style::Block> all, targets;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
            if (obj->m_editorLayer != DECO_LAYER && obj->m_editorLayer != depth::LAYER && isBlock(obj)) all.push_back(blockOf(obj));
        if (auto selected = editor->m_editorUI->getSelectedObjects())
            for (auto obj : CCArrayExt<GameObject*>(selected))
                if (isBlock(obj)) targets.push_back(blockOf(obj));
        if (targets.empty()) {
            removeLayer(editor, DECO_LAYER);
            targets = all;
        }
        if (Mod::get()->getSettingValue<bool>("copy-colors")) applyColors(editor, saved);
        gen::Out out;
        out.data = style::apply(saved, all, targets, DECO_LAYER, seedSetting(), out.count,
            static_cast<int>(Mod::get()->getSettingValue<int64_t>("density")),
            Mod::get()->getSettingValue<bool>("no-repeat"),
            Mod::get()->getSettingValue<bool>("rotate"),
            Mod::get()->getSettingValue<bool>("patterns"));
        commit(editor, out);
    }

    void add3D(LevelEditorLayer* editor) {
        removeLayer(editor, depth::LAYER);
        std::set<std::pair<int, int>> blocks;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
            if (obj->m_editorLayer == DECO_LAYER || obj->m_objectType != GameObjectType::Solid) continue;
            if (blockOf(obj).kind != "b") continue;
            blocks.insert({static_cast<int>(std::lround(obj->getPositionX())),
                           static_cast<int>(std::lround(obj->getPositionY()))});
        }
        gen::Out out;
        depth::build(out, blocks, static_cast<float>(Mod::get()->getSettingValue<int64_t>("depth")));
        commit(editor, out);
    }

    // Toggles the in-game "Hide" property on layout blocks.
    void toggleLayout(LevelEditorLayer* editor) {
        bool hide = false;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
            if (obj->m_editorLayer != DECO_LAYER && obj->m_editorLayer != depth::LAYER && isBlock(obj) && !obj->m_isHide) hide = true;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
            if (obj->m_editorLayer != DECO_LAYER && obj->m_editorLayer != depth::LAYER && isBlock(obj)) obj->m_isHide = hide;
        note(hide ? "Layout hidden in playtest" : "Layout shown", NotificationIcon::Success);
    }
}

class ArchitectPopup : public geode::Popup {
protected:
    LevelEditorLayer* m_editor = nullptr;
    TextInput* m_input = nullptr;
    CCLabelBMFont* m_difficultyLabel = nullptr;
    CCLabelBMFont* m_styleLabel = nullptr;
    int m_difficulty = 2;
    int m_style = 0;
    std::vector<CCNode*> m_pages[3];

    std::vector<std::string> styles() {
        std::vector<std::string> list{"Tech", "Hell", "Modern"};
        for (auto const& n : savedNames()) list.push_back(n);
        return list;
    }
    std::string styleName() {
        auto list = styles();
        return list[m_style % list.size()];
    }
    std::string text() { return std::string(m_input->getString()); }

    void cycle(int by) {
        int n = static_cast<int>(styles().size());
        m_style = (m_style + by + n) % n;
        m_styleLabel->setString(styleName().c_str());
    }
    void change(int by) {
        m_difficulty = (m_difficulty + by + 7) % 7;
        m_difficultyLabel->setString(gen::DIFFICULTIES[m_difficulty]);
    }
    void showPage(int page) {
        char const* titles[3] = {"Doolys Mod - Build", "Doolys Mod - Style", "Doolys Mod - Tools"};
        this->setTitle(titles[page]);
        for (int i = 0; i < 3; ++i)
            for (auto node : m_pages[i]) node->setVisible(i == page);
        m_input->setVisible(page != 2);
    }

    template <class F>
    CCNode* button(char const* label, CCPoint pos, F action) {
        auto sprite = ButtonSprite::create(label);
        sprite->setScale(0.65f);
        auto item = CCMenuItemExt::createSpriteExtra(sprite, [action](auto) { action(); });
        m_buttonMenu->addChildAtPosition(item, Anchor::Center, pos);
        return item;
    }
    CCLabelBMFont* label(char const* value, int page) {
        auto node = CCLabelBMFont::create(value, "goldFont.fnt");
        node->setScale(0.65f);
        m_mainLayer->addChildAtPosition(node, Anchor::Center, {0.f, 5.f});
        m_pages[page].push_back(node);
        return node;
    }

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(400.f, 270.f)) return false;
        m_editor = editor;

        m_input = TextInput::create(290.f, "prompt or style name");
        m_input->setCommonFilter(CommonFilter::Any);
        m_input->setMaxCharCount(120);
        m_mainLayer->addChildAtPosition(m_input, Anchor::Center, {0.f, 45.f});

        button("Build", {-100.f, 85.f}, [this] { showPage(0); });
        button("Style", {0.f, 85.f}, [this] { showPage(1); });
        button("Tools", {100.f, 85.f}, [this] { showPage(2); });

        auto add = [this](int page, char const* name, CCPoint pos, auto action) {
            m_pages[page].push_back(button(name, pos, action));
        };

        m_difficultyLabel = label(gen::DIFFICULTIES[m_difficulty], 0);
        add(0, "<", {-100.f, 5.f}, [this] { change(-1); });
        add(0, ">", {100.f, 5.f}, [this] { change(1); });
        add(0, "Make Level", {-80.f, -40.f}, [this] {
            makeLevel(m_editor, text(), m_difficulty);
            this->onClose(nullptr);
        });
        add(0, "Deco Only", {80.f, -40.f}, [this] {
            addDeco(m_editor, text());
            this->onClose(nullptr);
        });
        add(0, "XL Demon Layout", {0.f, -90.f}, [this] {
            makeLevel(m_editor, "xl cube ship wave ufo", 5, false);
            this->onClose(nullptr);
        });

        m_styleLabel = label("Tech", 1);
        add(1, "<", {-100.f, 5.f}, [this] { cycle(-1); });
        add(1, ">", {100.f, 5.f}, [this] { cycle(1); });
        add(1, "Apply Style", {-80.f, -40.f}, [this] {
            applyStyle(m_editor, styleName());
            this->onClose(nullptr);
        });
        add(1, "Save Style", {80.f, -40.f}, [this] {
            saveStyle(m_editor, text());
            this->onClose(nullptr);
        });
        add(1, "Delete Style", {0.f, -90.f}, [this] {
            deleteStyle(styleName());
            m_style = 0;
            cycle(0);
        });

        add(2, "Auto Build", {-80.f, 30.f}, [this] {
            buildAroundLayout(m_editor);
            this->onClose(nullptr);
        });
        add(2, "Add 3D", {80.f, 30.f}, [this] {
            add3D(m_editor);
            this->onClose(nullptr);
        });
        add(2, "Hide Layout", {-80.f, -20.f}, [this] {
            toggleLayout(m_editor);
            this->onClose(nullptr);
        });
        add(2, "Clear Auto", {80.f, -20.f}, [this] {
            removeLayer(m_editor, BUILD_LAYER);
            removeLayer(m_editor, DECO_LAYER);
            removeLayer(m_editor, depth::LAYER);
            this->onClose(nullptr);
        });
        add(2, "Help", {0.f, -75.f}, [] {
            FLAlertLayer::create("Help",
                "Build: type cube, ship, ufo or wave, plus short, long or xl.\n"
                "Style: decorate a few blocks, select them, name it, Save.\n"
                "Tools: back up your level first.", "OK")->show();
        });
        showPage(0);
        return true;
    }

public:
    static ArchitectPopup* create(LevelEditorLayer* editor) {
        auto popup = new ArchitectPopup();
        if (popup->init(editor)) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

class $modify(ArchitectPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);

        auto size = CCDirector::get()->getWinSize();
        float y = size.height - 30.f;
        auto button = [&](char const* label, auto action) {
            auto sprite = ButtonSprite::create(label);
            sprite->setScale(0.5f);
            auto item = CCMenuItemExt::createSpriteExtra(sprite, [this, action](auto) {
                action(m_editorLayer);
            });
            item->setPosition({size.width / 2.f, y});
            menu->addChild(item);
            y -= 24.f;
        };
        button("Doolys Mod", [](LevelEditorLayer* e) { ArchitectPopup::create(e)->show(); });
        return true;
    }
};

class $modify(DoolyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);
        auto sprite = ButtonSprite::create("Dooly");
        sprite->setScale(0.45f);
        auto item = CCMenuItemExt::createSpriteExtra(sprite, [this](auto) {
            ArchitectPopup::create(m_editorLayer)->show();
        });
        item->setPosition({110.f, CCDirector::get()->getWinSize().height - 55.f});
        menu->addChild(item);
        return true;
    }
};
