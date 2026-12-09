#pragma once

#include <optional>
#include <string>
#include <utility>

namespace Singularity
{
    enum class ErrorCode
    {
        None,
        InvalidArgument,
        ParseFailed,
        UnsupportedVersion,
        InvalidDocument,
        UnknownType,
        Duplicate,
        Failed
    };

    class Error
    {
    public:
        Error() = default;

        explicit Error(ErrorCode code, std::string message = {})
            : m_code(code)
            , m_message(std::move(message))
        {
        }

        [[nodiscard]] ErrorCode GetCode() const { return m_code; }
        [[nodiscard]] const std::string& GetMessage() const { return m_message; }
        [[nodiscard]] bool IsError() const { return m_code != ErrorCode::None; }
        [[nodiscard]] explicit operator bool() const { return IsError(); }

    private:
        ErrorCode m_code = ErrorCode::None;
        std::string m_message;
    };

    template<typename T>
    class Result
    {
    public:
        Result(T value)
            : m_value(std::move(value))
        {
        }

        Result(Error error)
            : m_error(std::move(error))
        {
        }

        [[nodiscard]] bool HasValue() const { return m_value.has_value(); }
        [[nodiscard]] explicit operator bool() const { return HasValue(); }

        [[nodiscard]] T& Value() { return m_value.value(); }
        [[nodiscard]] const T& Value() const { return m_value.value(); }
        [[nodiscard]] T&& Take() { return std::move(m_value.value()); }

        [[nodiscard]] const Error& GetError() const { return m_error; }

    private:
        std::optional<T> m_value;
        Error m_error;
    };

    template<>
    class Result<void>
    {
    public:
        Result() = default;

        Result(Error error)
            : m_error(std::move(error))
        {
        }

        [[nodiscard]] bool HasValue() const { return !m_error.IsError(); }
        [[nodiscard]] explicit operator bool() const { return HasValue(); }
        [[nodiscard]] const Error& GetError() const { return m_error; }

    private:
        Error m_error;
    };
}