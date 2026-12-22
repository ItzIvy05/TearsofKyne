#pragma once

// the game side publishes, only the widget's own AdvanceMovie touches the movie
class Widget {
public:
    Widget(const char* menuName, const char* fileName, int finalStage, int& x, int& y, int& scale) : menuName(menuName), fileName(fileName), _finalStage(finalStage), _x(x), _y(y), _scale(scale) {}

    void Show();
    void Hide();
    void CancelShow();
    void Publish(int stage, bool baseShow, bool snap);
    void Reset();
    void SetPosition(int x, int y);
    void SetScale(int scalePercent);

    [[nodiscard]] RE::IMenu* CreateMenu();
    void OnMovieLoaded();
    void Advance(RE::GFxMovieView* movie, float interval);

    const char* const menuName;
    const char* const fileName;

private:
    const int _finalStage;
    int& _x;
    int& _y;
    int& _scale;

    std::atomic<bool> _showQueued{false};
    std::atomic<int> _stage{-1};
    std::atomic<bool> _baseShow{false};
    std::atomic<bool> _snap{false};
    std::atomic<bool> _peekQueued{false};
    std::atomic<bool> _reset{false};
    std::atomic<bool> _layoutDirty{true};

    int _lastStage = -1;
    bool _visible = false;
    bool _peekActive = false;
    float _alpha = 0.0f;
    std::chrono::steady_clock::time_point _peekStart{};
    std::chrono::steady_clock::time_point _lastAdvance{};
};

namespace TearsWidget {
    void Init();
    void Refresh();
    bool RefreshOnceLoaded();
    void ResetSession();
    void NotifyMenuEvent(const char* menuName, bool opening);

    void SetPosition(int x, int y);
    void SetScale(int scalePercent);

    [[nodiscard]] bool IsPlayerLoaded();
    [[nodiscard]] bool IsInGameSession();
    [[nodiscard]] bool IsSuppressed();
}
