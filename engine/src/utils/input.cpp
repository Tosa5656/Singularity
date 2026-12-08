#include "singularity/utils/input.h"

namespace Singularity
{
    namespace Input
    {
        namespace
        {
            constexpr std::size_t ToKeyIndex(KeyCode key)
            {
                return static_cast<std::size_t>(key);
            }

            constexpr std::size_t ToMouseButtonIndex(MouseKeyCode button)
            {
                return static_cast<std::size_t>(button);
            }
        }

        InputManager::InputManager(SDL_Window* window) : m_window(window) {}

        void InputManager::SetWindow(SDL_Window* window)
        {
            if (m_window == window)
                return;

            if (m_window && m_cursorCaptured)
                SDL_SetWindowRelativeMouseMode(m_window, false);

            m_window = window;
            ResetState();

            if (m_window && m_cursorCaptured)
                SDL_SetWindowRelativeMouseMode(m_window, true);
        }

        void InputManager::Update()
        {
            const SDL_Window* window = GetFocusedWindow();
            const bool keyboardFocused = window && SDL_GetKeyboardFocus() == window;
            if (m_cursorCaptured && !keyboardFocused)
                SetCursorCaptured(false);

            const bool mouseFocused = window && SDL_GetMouseFocus() == window;

            int numKeys = 0;
            const bool* keys = SDL_GetKeyboardState(&numKeys);

            m_previousKeys = m_currentKeys;
            m_currentKeys.fill(false);
            const int keyCount = numKeys < static_cast<int>(SDL_SCANCODE_COUNT)
                ? numKeys
                : static_cast<int>(SDL_SCANCODE_COUNT);
            for (int key = 0; key < keyCount; ++key)
            {
                if (keyboardFocused && keys[key])
                    m_currentKeys[static_cast<std::size_t>(key)] = true;
            }

            float mouseX = 0.0f;
            float mouseY = 0.0f;
            const SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mouseX, &mouseY);

            m_previousMouseButtons = m_currentMouseButtons;
            m_currentMouseButtons.fill(false);
            const bool mouseActive = mouseFocused || m_cursorCaptured;
            for (std::size_t button = 1; button < kMouseButtonCount; ++button)
            {
                if (mouseActive && (buttons & SDL_BUTTON_MASK(static_cast<int>(button))))
                    m_currentMouseButtons[button] = true;
            }

            if (mouseFocused)
            {
                m_mousePosition = glm::vec2(mouseX, mouseY);
            }
            else if (window && !m_cursorCaptured)
            {
                float globalX = 0.0f;
                float globalY = 0.0f;
                SDL_GetGlobalMouseState(&globalX, &globalY);

                int windowX = 0;
                int windowY = 0;
                SDL_GetWindowPosition(m_window, &windowX, &windowY);

                m_mousePosition = glm::vec2(
                    globalX - static_cast<float>(windowX),
                    globalY - static_cast<float>(windowY));
            }

            float deltaX = 0.0f;
            float deltaY = 0.0f;
            SDL_GetRelativeMouseState(&deltaX, &deltaY);

            if (mouseActive)
                m_mouseDelta = glm::vec2(deltaX, deltaY);
            else
                m_mouseDelta = glm::vec2(0.0f);
        }

        bool InputManager::IsDown(KeyCode key) const
        {
            const std::size_t index = ToKeyIndex(key);
            return index < m_currentKeys.size() && m_currentKeys[index];
        }

        bool InputManager::IsUp(KeyCode key) const
        {
            return !IsDown(key);
        }

        bool InputManager::IsPressed(KeyCode key) const
        {
            const std::size_t index = ToKeyIndex(key);
            if (index >= m_currentKeys.size())
                return false;
            return m_currentKeys[index] && !m_previousKeys[index];
        }

        bool InputManager::IsReleased(KeyCode key) const
        {
            const std::size_t index = ToKeyIndex(key);
            if (index >= m_currentKeys.size())
                return false;
            return !m_currentKeys[index] && m_previousKeys[index];
        }

        bool InputManager::IsMouseDown(MouseKeyCode button) const
        {
            const std::size_t index = ToMouseButtonIndex(button);
            return index < m_currentMouseButtons.size() && m_currentMouseButtons[index];
        }

        bool InputManager::IsMouseUp(MouseKeyCode button) const
        {
            return !IsMouseDown(button);
        }

        bool InputManager::IsMousePressed(MouseKeyCode button) const
        {
            const std::size_t index = ToMouseButtonIndex(button);
            if (index >= m_currentMouseButtons.size())
                return false;
            return m_currentMouseButtons[index] && !m_previousMouseButtons[index];
        }

        bool InputManager::IsMouseReleased(MouseKeyCode button) const
        {
            const std::size_t index = ToMouseButtonIndex(button);
            if (index >= m_currentMouseButtons.size())
                return false;
            return !m_currentMouseButtons[index] && m_previousMouseButtons[index];
        }

        bool InputManager::IsAnyKeyDown() const
        {
            for (bool down : m_currentKeys)
            {
                if (down)
                    return true;
            }
            return false;
        }

        bool InputManager::IsAnyKeyPressed() const
        {
            for (std::size_t key = 0; key < m_currentKeys.size(); ++key)
            {
                if (m_currentKeys[key] && !m_previousKeys[key])
                    return true;
            }
            return false;
        }

        bool InputManager::IsAnyMouseDown() const
        {
            for (bool down : m_currentMouseButtons)
            {
                if (down)
                    return true;
            }
            return false;
        }

        bool InputManager::IsAnyMousePressed() const
        {
            for (std::size_t button = 0; button < m_currentMouseButtons.size(); ++button)
            {
                if (m_currentMouseButtons[button] && !m_previousMouseButtons[button])
                    return true;
            }
            return false;
        }

        bool InputManager::IsAnyInputDown() const
        {
            return IsAnyKeyDown() || IsAnyMouseDown();
        }

        bool InputManager::IsAnyInputPressed() const
        {
            return IsAnyKeyPressed() || IsAnyMousePressed();
        }

        void InputManager::SetCursorCaptured(bool captured)
        {
            if (m_cursorCaptured == captured)
                return;

            m_cursorCaptured = captured;
            m_mouseDelta = glm::vec2(0.0f);

            if (m_window)
                SDL_SetWindowRelativeMouseMode(m_window, captured);
        }

        void InputManager::ResetState()
        {
            m_previousKeys.fill(false);
            m_currentKeys.fill(false);
            m_previousMouseButtons.fill(false);
            m_currentMouseButtons.fill(false);
            m_mousePosition = glm::vec2(0.0f);
            m_mouseDelta = glm::vec2(0.0f);
        }

        void InputManager::PushFocus(SDL_Window *window)
        {
            if (window && std::find(m_focusStack.begin(), m_focusStack.end(), window) == m_focusStack.end())
                m_focusStack.push_back(window);
        }

        void InputManager::PopFocus(SDL_Window *window)
        {
            auto it = std::find(m_focusStack.begin(), m_focusStack.end(), window);
            if (it != m_focusStack.end())
                m_focusStack.erase(it);
        }

        bool InputManager::IsWindowFocused(SDL_Window* window) const
        {
            return GetFocusedWindow() == window;
        }

        bool InputManager::IsWindowInFocusStack(SDL_Window* window) const
        {
            return std::find(m_focusStack.begin(), m_focusStack.end(), window) != m_focusStack.end();
        }

        void InputManager::StartTextInput(SDL_Window* window)
        {
            if (window)
                SDL_StartTextInput(window);
        }

        void InputManager::StopTextInput(SDL_Window* window)
        {
            if (window)
                SDL_StopTextInput(window);
        }

        std::string InputManager::GetImeComposition() const
        {
            return m_imeComposition;
        }

        uint32_t InputManager::GetImeCursor() const
        {
            return m_imeCursor;
        }

        void InputManager::SetClipboardText(SDL_Window*, const std::string& text)
        {
            SDL_SetClipboardText(text.c_str());
        }

        std::string InputManager::GetClipboardText(SDL_Window*)
        {
            const char* text = SDL_GetClipboardText();
            return text ? std::string(text) : std::string();
        }

        bool InputManager::HasClipboardText(SDL_Window*) const
        {
            return SDL_HasClipboardText();
        }
    }
}