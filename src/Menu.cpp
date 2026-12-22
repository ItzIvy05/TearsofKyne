#include "Menu.h"

#include "Manager.h"
#include "Utils.h"

namespace {
    std::atomic<bool> s_menuSuppressed{true};
    std::atomic<bool> s_inGameSession{false};
    std::atomic<bool> s_waitingForPlayer{true};

    constexpr const char* VAR_ROOT_VISIBLE = "_root._visible";
    constexpr const char* VAR_VISIBLE = "_root.widget._visible";
    constexpr const char* VAR_ALPHA = "_root.widget._alpha";
    constexpr const char* VAR_X = "_root.widget._x";
    constexpr const char* VAR_Y = "_root.widget._y";
    constexpr const char* VAR_XSCALE = "_root.widget._xscale";
    constexpr const char* VAR_YSCALE = "_root.widget._yscale";
    constexpr const char* FN_SET_LEVEL = "_root.widget.setBathColorLevel";

    constexpr float FADE_PER_SECOND = 100.0f / 0.36f;

    Widget s_widget{"TearsWidgetMenu", "exported/widgets/TearsStatus", 4, Settings::g_hudX, Settings::g_hudY, Settings::g_widgetScale};

    class WidgetMenu : public RE::IMenu {
    public:
        explicit WidgetMenu(Widget& widget) : _widget(widget) {
            depthPriority = RE::UI_DEPTH_PRIORITY::k3DUnderHUD;
            menuFlags.set(RE::UI_MENU_FLAGS::kAlwaysOpen, RE::UI_MENU_FLAGS::kAllowSaving, RE::UI_MENU_FLAGS::kRequiresUpdate, RE::UI_MENU_FLAGS::kAdvancesUnderPauseMenu);
            if (RE::BSScaleformManager::GetSingleton()->LoadMovie(this, uiMovie, widget.fileName)) {
                logger::info("[Widget] '{}.swf' loaded.", widget.fileName);
            } else {
                logger::error("[Widget] Could not load '{}.swf'.", widget.fileName);
            }
            widget.OnMovieLoaded();
        }

        void AdvanceMovie(float a_interval, std::uint32_t) override {
            if (uiMovie) {
                _widget.Advance(uiMovie.get(), a_interval);
            }
        }

    private:
        Widget& _widget;
    };

    RE::IMenu* CreateTearsMenu() { return s_widget.CreateMenu(); }

    void SetNumber(RE::GFxMovieView* movie, const char* path, double value) {
        RE::GFxValue v;
        v.SetNumber(value);
        movie->SetVariable(path, v);
    }

    void SetBool(RE::GFxMovieView* movie, const char* path, bool value) {
        RE::GFxValue v;
        v.SetBoolean(value);
        movie->SetVariable(path, v);
    }

    void ApplyAlpha(RE::GFxMovieView* movie, float alpha) {
        if (alpha <= 0.0f) {
            SetBool(movie, VAR_VISIBLE, false);
            return;
        }
        SetBool(movie, VAR_ROOT_VISIBLE, true);
        SetBool(movie, VAR_VISIBLE, true);
        SetNumber(movie, VAR_ALPHA, alpha);
    }

    bool IsBlockingMenuOpen() {
        static constexpr std::array<std::string_view, 22> blockingMenus = {
            "BarterMenu",    "Book Menu",     "Console",       "ContainerMenu",  "Crafting Menu", "Dialogue Menu",
            "FavoritesMenu", "GiftMenu",      "InventoryMenu", "Journal Menu",   "Loading Menu",  "Lockpicking Menu",
            "MagicMenu",     "Main Menu",     "MapMenu",       "MessageBoxMenu", "RaceSex Menu",  "Sleep/Wait Menu",
            "StatsMenu",     "Training Menu", "TweenMenu",     "Tutorial Menu"};
        auto* ui = RE::UI::GetSingleton();
        for (const auto name : blockingMenus) {
            if (ui->IsMenuOpen(name)) return true;
        }
        return false;
    }

    // the session starts once the player stands in the world
    void UpdateSession() {
        s_widget.Show();

        const bool playerLoaded = TearsWidget::IsPlayerLoaded();
        s_waitingForPlayer.store(!playerLoaded);

        auto* ui = RE::UI::GetSingleton();
        if (!s_inGameSession.load() && playerLoaded && !ui->IsMenuOpen(RE::MainMenu::MENU_NAME) && !ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) && !ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME)) {
            s_inGameSession.store(true);
            SKSE::GetTaskInterface()->AddTask(WaterskinUtils::SyncWithSystem);
            logger::info("[TearsWidget] In-game session ready.");
        }

        s_menuSuppressed.store(!s_inGameSession.load() || !playerLoaded || IsBlockingMenuOpen());
    }
}

void Widget::Show() {
    auto* ui = RE::UI::GetSingleton();
    if (ui->IsMenuOpen(menuName)) {
        _showQueued.store(false);
        return;
    }
    if (!ui->IsMenuOpen(RE::HUDMenu::MENU_NAME)) return;
    if (_showQueued.exchange(true)) return;
    RE::UIMessageQueue::GetSingleton()->AddMessage(menuName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
}

void Widget::Hide() {
    _showQueued.store(false);
    if (RE::UI::GetSingleton()->IsMenuOpen(menuName)) {
        RE::UIMessageQueue::GetSingleton()->AddMessage(menuName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
    }
}

void Widget::CancelShow() { _showQueued.store(false); }

void Widget::Publish(int stage, bool baseShow, bool snap) {
    const int previousStage = _stage.exchange(stage);
    if (previousStage >= 0 && stage >= 0 && stage != previousStage) {
        _peekQueued.store(true);
    }
    _baseShow.store(baseShow);
    if (snap) {
        _snap.store(true);
    }
}

void Widget::Reset() {
    Publish(-1, false, true);
    _peekQueued.store(false);
    _reset.store(true);
}

void Widget::SetPosition(int x, int y) {
    _x = x;
    _y = y;
    _layoutDirty.store(true);
}

void Widget::SetScale(int scalePercent) {
    _scale = std::clamp(scalePercent, 10, 150);
    _layoutDirty.store(true);
}

RE::IMenu* Widget::CreateMenu() { return new WidgetMenu(*this); }

void Widget::OnMovieLoaded() {
    _showQueued.store(false);
    _lastStage = -1;
    _visible = false;
    _peekActive = false;
    _alpha = 0.0f;
    _lastAdvance = std::chrono::steady_clock::now();
    _layoutDirty.store(true);
}

void Widget::Advance(RE::GFxMovieView* movie, float interval) {
    movie->Advance(interval);

    const auto now = std::chrono::steady_clock::now();
    const float elapsed = std::chrono::duration<float>(now - _lastAdvance).count();
    _lastAdvance = now;

    if (_reset.exchange(false)) {
        _lastStage = -1;
        _peekActive = false;
    }

    if (_layoutDirty.exchange(false)) {
        SetNumber(movie, VAR_X, _x);
        SetNumber(movie, VAR_Y, _y);
        SetNumber(movie, VAR_XSCALE, _scale);
        SetNumber(movie, VAR_YSCALE, _scale);
    }

    const bool snap = _snap.exchange(false) || !Settings::g_widgetAutoHide;
    const bool baseShow = _baseShow.load();
    const int stage = _stage.load();

    if (stage != _lastStage) {
        if (stage >= 0) {
            RE::GFxValue level;
            level.SetNumber(std::clamp(stage + 1, 1, _finalStage + 1));
            movie->Invoke(FN_SET_LEVEL, nullptr, &level, 1);
        }
        _lastStage = stage;
    }

    if (_peekQueued.exchange(false)) {
        _peekActive = Settings::g_widgetAutoHide && stage < _finalStage;
        _peekStart = now;
    }
    if (stage < 0) {
        _peekActive = false;
    }

    // a peek that starts behind a menu waits until the widget can be seen
    if (_peekActive && _visible && now - _peekStart >= std::chrono::seconds(std::clamp(Settings::g_widgetHoldSeconds, 3, 60))) {
        _peekActive = false;
    }

    const bool visible = baseShow && (!Settings::g_widgetAutoHide || stage >= _finalStage || _peekActive);
    if (visible && !_visible) {
        _peekStart = now;
    }
    _visible = visible;

    float target = 0.0f;
    if (visible) {
        target = 100.0f;
    }
    if (_alpha == target) {
        return;
    }

    if (snap) {
        _alpha = target;
    } else if (visible) {
        _alpha = std::min(target, _alpha + elapsed * FADE_PER_SECOND);
    } else {
        _alpha = std::max(target, _alpha - elapsed * FADE_PER_SECOND);
    }
    ApplyAlpha(movie, _alpha);
}

void TearsWidget::Init() { RE::UI::GetSingleton()->Register(s_widget.menuName, CreateTearsMenu); }

void TearsWidget::Refresh() {
    UpdateSession();

    if (!s_inGameSession.load()) {
        s_widget.Publish(-1, false, false);
        return;
    }

    const auto* manager = WaterNeedManager::GetSingleton();
    s_widget.Publish(manager->GetStage(), Settings::g_hudVisible && !s_menuSuppressed.load() && manager->IsSystemEnabled() && !manager->IsPausedForVampire(), false);
}

bool TearsWidget::RefreshOnceLoaded() {
    if (!s_waitingForPlayer.load() || !IsPlayerLoaded()) return false;
    Refresh();
    return true;
}

void TearsWidget::ResetSession() {
    s_inGameSession.store(false);
    s_widget.Reset();
    UpdateSession();
}

void TearsWidget::NotifyMenuEvent(const char* menuName, bool opening) {
    const std::string_view name = menuName;
    if (opening && name == RE::MainMenu::MENU_NAME) {
        ResetSession();
        return;
    }
    if (opening && name == RE::LoadingMenu::MENU_NAME) {
        s_widget.Reset();
        UpdateSession();
        return;
    }
    if (!opening && name == RE::HUDMenu::MENU_NAME) {
        s_widget.Hide();
    }
    Refresh();
}

void TearsWidget::SetPosition(int x, int y) { s_widget.SetPosition(x, y); }

void TearsWidget::SetScale(int scalePercent) { s_widget.SetScale(scalePercent); }

bool TearsWidget::IsPlayerLoaded() {
    auto* player = RE::PlayerCharacter::GetSingleton();
    return player && player->Is3DLoaded() && player->GetParentCell();
}

bool TearsWidget::IsInGameSession() { return s_inGameSession.load(); }

bool TearsWidget::IsSuppressed() { return s_menuSuppressed.load(); }
