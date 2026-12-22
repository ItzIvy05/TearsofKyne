#include "Events.h"

#include "Menu.h"
#include "SurvivalWidgets.h"
#include "Utils.h"

namespace Events {
    namespace {
        class MenuWatcher final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>, public REX::Singleton<MenuWatcher> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
                if (event) {
                    TearsWidget::NotifyMenuEvent(event->menuName.c_str(), event->opening);
                    SurvivalWidgets::NotifyMenuEvent(event->menuName.c_str(), event->opening);
                    if (!event->opening) {
                        WaterskinUtils::OnMenuClosed();
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class FillPowerWatcher final : public RE::BSTEventSink<SKSE::ModCallbackEvent>, public REX::Singleton<FillPowerWatcher> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
                if (event && event->eventName == "TOK_FillWater") {
                    SKSE::GetTaskInterface()->AddTask([] { WaterskinUtils::TryFill(); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        class SurvivalNeedWatcher final : public RE::BSTEventSink<RE::TESActiveEffectApplyRemoveEvent>, public REX::Singleton<SurvivalNeedWatcher> {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESActiveEffectApplyRemoveEvent* event, RE::BSTEventSource<RE::TESActiveEffectApplyRemoveEvent>*) override {
                if (event && event->target.get() == RE::PlayerCharacter::GetSingleton() && !_pending.exchange(true)) {
                    SKSE::GetTaskInterface()->AddTask(Update);
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            static void Update() {
                _pending.store(false);
                SurvivalWidgets::Notify();
            }

            static inline std::atomic<bool> _pending{false};
        };
    }

    void RegisterAll() {
        RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(MenuWatcher::GetSingleton());
        SKSE::GetModCallbackEventSource()->AddEventSink(FillPowerWatcher::GetSingleton());

        if (SurvivalWidgets::IsAvailable()) {
            RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESActiveEffectApplyRemoveEvent>(SurvivalNeedWatcher::GetSingleton());
        }

        logger::info("[Events] Registered event sinks.");
    }
}