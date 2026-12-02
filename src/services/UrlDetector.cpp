#include "services/UrlDetector.h"

namespace notebar {

namespace {

constexpr std::string_view kWhitespace = " \t\r\n\v\f";

bool isControlOrSpace(char c) noexcept {
    const auto code = static_cast<unsigned char>(c);
    return code <= 0x20 || code == 0x7F;
}

bool isAsciiAlnum(char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

char toLower(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (toLower(a[i]) != toLower(b[i])) {
            return false;
        }
    }
    return true;
}

bool startsWithIgnoreCase(std::string_view text, std::string_view prefix) noexcept {
    return text.size() >= prefix.size() && equalsIgnoreCase(text.substr(0, prefix.size()), prefix);
}

std::string_view trim(std::string_view text) noexcept {
    const std::size_t first = text.find_first_not_of(kWhitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(kWhitespace);
    return text.substr(first, last - first + 1);
}

bool isValidLabel(std::string_view label) noexcept {
    if (label.empty() || label.size() > 63) {
        return false;
    }
    if (label.front() == '-' || label.back() == '-') {
        return false;
    }
    for (const char c : label) {
        const bool nonAscii = static_cast<unsigned char>(c) >= 0x80; // IDN у UTF-8
        if (!isAsciiAlnum(c) && c != '-' && c != '_' && !nonAscii) {
            return false;
        }
    }
    return true;
}

bool isValidHostName(std::string_view host) noexcept {
    if (host.empty() || host.size() > 253) {
        return false;
    }
    std::size_t start = 0;
    while (true) {
        const std::size_t dot = host.find('.', start);
        const std::size_t length =
            (dot == std::string_view::npos) ? std::string_view::npos : dot - start;
        if (!isValidLabel(host.substr(start, length))) {
            return false;
        }
        if (dot == std::string_view::npos) {
            return true;
        }
        start = dot + 1;
    }
}

bool isValidIpv6Literal(std::string_view host) noexcept {
    if (host.size() < 3 || host.front() != '[' || host.back() != ']') {
        return false;
    }
    for (const char c : host.substr(1, host.size() - 2)) {
        const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!hex && c != ':' && c != '.') {
            return false;
        }
    }
    return true;
}

bool isValidPort(std::string_view port) noexcept {
    if (port.empty() || port.size() > 5) {
        return false;
    }
    unsigned value = 0;
    for (const char c : port) {
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * 10 + static_cast<unsigned>(c - '0');
    }
    return value <= 65535;
}

// authority = [userinfo@]host[:port]
bool isValidAuthority(std::string_view authority) noexcept {
    const std::size_t at = authority.rfind('@');
    if (at != std::string_view::npos) {
        authority.remove_prefix(at + 1);
    }
    if (authority.empty()) {
        return false;
    }

    std::string_view host = authority;
    std::string_view port;
    bool hasPort = false;

    if (authority.front() == '[') {
        const std::size_t close = authority.find(']');
        if (close == std::string_view::npos) {
            return false;
        }
        host = authority.substr(0, close + 1);
        const std::string_view rest = authority.substr(close + 1);
        if (!rest.empty()) {
            if (rest.front() != ':') {
                return false;
            }
            port = rest.substr(1);
            hasPort = true;
        }
        if (!isValidIpv6Literal(host)) {
            return false;
        }
    } else {
        const std::size_t colon = authority.rfind(':');
        if (colon != std::string_view::npos) {
            host = authority.substr(0, colon);
            port = authority.substr(colon + 1);
            hasPort = true;
        }
        if (!isValidHostName(host)) {
            return false;
        }
    }
    return !hasPort || isValidPort(port);
}

} // namespace

bool UrlDetector::isUrl(std::string_view input) {
    const std::string_view text = trim(input);
    if (text.empty() || text.size() > kMaxLength) {
        return false;
    }
    for (const char c : text) {
        if (isControlOrSpace(c)) {
            return false;
        }
    }

    std::string_view rest = text;
    const std::size_t separator = text.find("://");
    if (separator != std::string_view::npos) {
        const std::string_view scheme = text.substr(0, separator);
        const bool allowed = equalsIgnoreCase(scheme, "http") ||
                             equalsIgnoreCase(scheme, "https") || equalsIgnoreCase(scheme, "ftp");
        if (!allowed) {
            return false;
        }
        rest = text.substr(separator + 3);
    } else if (!startsWithIgnoreCase(text, "www.")) {
        return false;
    }

    const std::size_t end = rest.find_first_of("/?#");
    return isValidAuthority(rest.substr(0, end));
}

} // namespace notebar