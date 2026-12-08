#pragma once

#include <singularitylib_export.h>
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/glm.hpp>
#include <algorithm>
#include <string>
#include <vector>

namespace Singularity
{
    namespace Input
    {
        enum class KeyCode : int
        {
            Space = SDL_SCANCODE_SPACE,
            Apostrophe = SDL_SCANCODE_APOSTROPHE,
            Comma = SDL_SCANCODE_COMMA,
            Minus = SDL_SCANCODE_MINUS,
            Period = SDL_SCANCODE_PERIOD,
            Slash = SDL_SCANCODE_SLASH,
            Key0 = SDL_SCANCODE_0,
            Key1 = SDL_SCANCODE_1,
            Key2 = SDL_SCANCODE_2,
            Key3 = SDL_SCANCODE_3,
            Key4 = SDL_SCANCODE_4,
            Key5 = SDL_SCANCODE_5,
            Key6 = SDL_SCANCODE_6,
            Key7 = SDL_SCANCODE_7,
            Key8 = SDL_SCANCODE_8,
            Key9 = SDL_SCANCODE_9,
            Semicolon = SDL_SCANCODE_SEMICOLON,
            Equal = SDL_SCANCODE_EQUALS,
            A = SDL_SCANCODE_A,
            B = SDL_SCANCODE_B,
            C = SDL_SCANCODE_C,
            D = SDL_SCANCODE_D,
            E = SDL_SCANCODE_E,
            F = SDL_SCANCODE_F,
            G = SDL_SCANCODE_G,
            H = SDL_SCANCODE_H,
            I = SDL_SCANCODE_I,
            J = SDL_SCANCODE_J,
            K = SDL_SCANCODE_K,
            L = SDL_SCANCODE_L,
            M = SDL_SCANCODE_M,
            N = SDL_SCANCODE_N,
            O = SDL_SCANCODE_O,
            P = SDL_SCANCODE_P,
            Q = SDL_SCANCODE_Q,
            R = SDL_SCANCODE_R,
            S = SDL_SCANCODE_S,
            T = SDL_SCANCODE_T,
            U = SDL_SCANCODE_U,
            V = SDL_SCANCODE_V,
            W = SDL_SCANCODE_W,
            X = SDL_SCANCODE_X,
            Y = SDL_SCANCODE_Y,
            Z = SDL_SCANCODE_Z,
            LeftBracket = SDL_SCANCODE_LEFTBRACKET,
            Backslash = SDL_SCANCODE_BACKSLASH,
            RightBracket = SDL_SCANCODE_RIGHTBRACKET,
            GraveAccent = SDL_SCANCODE_GRAVE,
            World1 = SDL_SCANCODE_NONUSBACKSLASH,
            World2 = SDL_SCANCODE_NONUSHASH,
            Escape = SDL_SCANCODE_ESCAPE,
            Enter = SDL_SCANCODE_RETURN,
            Tab = SDL_SCANCODE_TAB,
            Backspace = SDL_SCANCODE_BACKSPACE,
            Insert = SDL_SCANCODE_INSERT,
            Delete = SDL_SCANCODE_DELETE,
            Right = SDL_SCANCODE_RIGHT,
            Left = SDL_SCANCODE_LEFT,
            Down = SDL_SCANCODE_DOWN,
            Up = SDL_SCANCODE_UP,
            PageUp = SDL_SCANCODE_PAGEUP,
            PageDown = SDL_SCANCODE_PAGEDOWN,
            Home = SDL_SCANCODE_HOME,
            End = SDL_SCANCODE_END,
            CapsLock = SDL_SCANCODE_CAPSLOCK,
            ScrollLock = SDL_SCANCODE_SCROLLLOCK,
            NumLock = SDL_SCANCODE_NUMLOCKCLEAR,
            PrintScreen = SDL_SCANCODE_PRINTSCREEN,
            Pause = SDL_SCANCODE_PAUSE,
            F1 = SDL_SCANCODE_F1,
            F2 = SDL_SCANCODE_F2,
            F3 = SDL_SCANCODE_F3,
            F4 = SDL_SCANCODE_F4,
            F5 = SDL_SCANCODE_F5,
            F6 = SDL_SCANCODE_F6,
            F7 = SDL_SCANCODE_F7,
            F8 = SDL_SCANCODE_F8,
            F9 = SDL_SCANCODE_F9,
            F10 = SDL_SCANCODE_F10,
            F11 = SDL_SCANCODE_F11,
            F12 = SDL_SCANCODE_F12,
            F13 = SDL_SCANCODE_F13,
            F14 = SDL_SCANCODE_F14,
            F15 = SDL_SCANCODE_F15,
            F16 = SDL_SCANCODE_F16,
            F17 = SDL_SCANCODE_F17,
            F18 = SDL_SCANCODE_F18,
            F19 = SDL_SCANCODE_F19,
            F20 = SDL_SCANCODE_F20,
            F21 = SDL_SCANCODE_F21,
            F22 = SDL_SCANCODE_F22,
            F23 = SDL_SCANCODE_F23,
            F24 = SDL_SCANCODE_F24,
            F25 = SDL_SCANCODE_EXECUTE,
            Kp0 = SDL_SCANCODE_KP_0,
            Kp1 = SDL_SCANCODE_KP_1,
            Kp2 = SDL_SCANCODE_KP_2,
            Kp3 = SDL_SCANCODE_KP_3,
            Kp4 = SDL_SCANCODE_KP_4,
            Kp5 = SDL_SCANCODE_KP_5,
            Kp6 = SDL_SCANCODE_KP_6,
            Kp7 = SDL_SCANCODE_KP_7,
            Kp8 = SDL_SCANCODE_KP_8,
            Kp9 = SDL_SCANCODE_KP_9,
            KpDecimal = SDL_SCANCODE_KP_PERIOD,
            KpDivide = SDL_SCANCODE_KP_DIVIDE,
            KpMultiply = SDL_SCANCODE_KP_MULTIPLY,
            KpSubtract = SDL_SCANCODE_KP_MINUS,
            KpAdd = SDL_SCANCODE_KP_PLUS,
            KpEnter = SDL_SCANCODE_KP_ENTER,
            KpEqual = SDL_SCANCODE_KP_EQUALS,
            LeftShift = SDL_SCANCODE_LSHIFT,
            LeftControl = SDL_SCANCODE_LCTRL,
            LeftAlt = SDL_SCANCODE_LALT,
            LeftSuper = SDL_SCANCODE_LGUI,
            RightShift = SDL_SCANCODE_RSHIFT,
            RightControl = SDL_SCANCODE_RCTRL,
            RightAlt = SDL_SCANCODE_RALT,
            RightSuper = SDL_SCANCODE_RGUI,
            Menu = SDL_SCANCODE_MENU
        };

        enum class MouseKeyCode : int
        {
            MouseLeft = SDL_BUTTON_LEFT,
            MouseMiddle = SDL_BUTTON_MIDDLE,
            MouseRight = SDL_BUTTON_RIGHT,
            Mouse4 = SDL_BUTTON_X1,
            Mouse5 = SDL_BUTTON_X2,
            Mouse6 = 6,
            Mouse7 = 7,
            Mouse8 = 8
        };

        class SINGULARITY_EXPORT InputManager
        {
        public:
            InputManager() = default;
            explicit InputManager(SDL_Window* window);

            [[nodiscard]] bool IsDown(KeyCode key) const;
            [[nodiscard]] bool IsUp(KeyCode key) const;
            [[nodiscard]] bool IsPressed(KeyCode key) const;
            [[nodiscard]] bool IsReleased(KeyCode key) const;

            [[nodiscard]] bool IsMouseDown(MouseKeyCode button) const;
            [[nodiscard]] bool IsMouseUp(MouseKeyCode button) const;
            [[nodiscard]] bool IsMousePressed(MouseKeyCode button) const;
            [[nodiscard]] bool IsMouseReleased(MouseKeyCode button) const;

            [[nodiscard]] bool IsAnyKeyDown() const;
            [[nodiscard]] bool IsAnyKeyPressed() const;

            [[nodiscard]] bool IsAnyMouseDown() const;
            [[nodiscard]] bool IsAnyMousePressed() const;

            [[nodiscard]] bool IsAnyInputDown() const;
            [[nodiscard]] bool IsAnyInputPressed() const;

            [[nodiscard]] glm::vec2 GetMousePosition() const { return m_mousePosition; }
            [[nodiscard]] glm::vec2 GetMouseDelta() const { return m_mouseDelta; }
            [[nodiscard]] bool IsCursorCaptured() const { return m_cursorCaptured; }
            void SetCursorCaptured(bool captured);

            void PushFocus(SDL_Window* window);
            void PopFocus(SDL_Window* window);
            [[nodiscard]] SDL_Window* GetFocusedWindow() const { return m_focusStack.empty() ? m_window : m_focusStack.back(); }
            [[nodiscard]] bool IsWindowFocused(SDL_Window* window) const;
            [[nodiscard]] bool IsWindowInFocusStack(SDL_Window* window) const;

            void StartTextInput(SDL_Window* window);
            void StopTextInput(SDL_Window* window);
            [[nodiscard]] std::string GetImeComposition() const;
            [[nodiscard]] uint32_t GetImeCursor() const;

            void SetClipboardText(SDL_Window* window, const std::string& text);
            [[nodiscard]] std::string GetClipboardText(SDL_Window* window);
            [[nodiscard]] bool HasClipboardText(SDL_Window* window) const;

            void Update();
            void SetWindow(SDL_Window* window);

        private:
            static constexpr std::size_t kMouseButtonCount =
                static_cast<std::size_t>(MouseKeyCode::Mouse8) + 1;

            void ResetState();

            SDL_Window* m_window = nullptr;
            std::array<bool, SDL_SCANCODE_COUNT> m_previousKeys{};
            std::array<bool, SDL_SCANCODE_COUNT> m_currentKeys{};
            std::array<bool, kMouseButtonCount> m_previousMouseButtons{};
            std::array<bool, kMouseButtonCount> m_currentMouseButtons{};
            glm::vec2 m_mousePosition{0.0f};
            glm::vec2 m_mouseDelta{0.0f};
            bool m_cursorCaptured = false;
            std::vector<SDL_Window*> m_focusStack;
            std::string m_imeComposition;
            std::string m_textInputBuffer;
            uint32_t m_imeCursor = 0;
            std::string m_clipboardText;
            bool m_clipboardHasText = false;
        };
    }
}