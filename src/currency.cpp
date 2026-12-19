// SPDX-License-Identifier: GPL-3.0-only
// What the player owns. The numbers in memory are guarded by the game, so they are taken from its own texts: it fills a
// wallet in every menu, also while that wallet is closed, and shows others in shops, towers, the Krypt and after a fight.
#include <algorithm>
#include <map>
#include <utility>

#include "paths.h"
#include "reader.h"
#include "screens.h"

namespace mka {
namespace {

// In speaking order. The last three names are the ones the Kombat Kard writes beside the pictures.
constexpr const wchar_t* kOrder[] = {L"Koins", L"Time Krystals", L"Soul Fragments", L"Hearts", L"Kombat Points", L"Skip Fight Tokens", L"Easy Fatality Tokens", L"Gear Level Up Tokens"};

// By the label of the picture or by the name of its token, in small letters.
std::wstring currency_of(const std::string& icon) {
    static const std::map<std::string, const wchar_t*> kNames = {
        {"koin", L"Koins"}, {"premium", L"Time Krystals"}, {"soul", L"Soul Fragments"}, {"heart", L"Hearts"}, {"kombatpoint", L"Kombat Points"}, {"kombatpt", L"Kombat Points"},
        {"skipfight", L"Skip Fight Tokens"}, {"easyfatality", L"Easy Fatality Tokens"}, {"easyfat", L"Easy Fatality Tokens"}, {"xpboost", L"Gear Level Up Tokens"}};
    const auto name = kNames.find(icon);
    return name == kNames.end() ? std::wstring() : name->second;
}

bool is_amount(const std::wstring& text) {
    return has_word(text) && std::all_of(text.begin(), text.end(), [](wchar_t c) { return (c >= L'0' && c <= L'9') || c == L',' || c == L'.' || c == L' '; });
}

}  // namespace

// The currencies and amounts a wallet text tells; nothing for any other text and while the currency is not known.
std::vector<std::pair<std::wstring, std::wstring>> Reader::wallet_amounts(const Movie& m, const std::string& path) const {
    const auto text = m.texts.find(path);
    if (text == m.texts.end() || !has_word(text->second.value)) return {};
    const std::wstring& value = text->second.value;
    if (ends_with(path, "PauseMenuWalletText.text") || ends_with(path, "MoveListWalletText.text")) {  // "[skipFight] 0 [easyFat] 0"
        std::vector<std::pair<std::wstring, std::wstring>> out;
        for (size_t at = value.find(L'['); at != std::wstring::npos;) {
            const size_t end = value.find(L']', at), next = value.find(L'[', at + 1);
            if (end == std::wstring::npos || end > next) return {};
            std::string token;
            for (size_t i = at + 1; i < end; ++i) token += static_cast<char>(value[i]);
            std::wstring amount = value.substr(end + 1, next == std::wstring::npos ? next : next - end - 1);
            amount.erase(0, amount.find_first_not_of(L' '));
            while (!amount.empty() && amount.back() == L' ') amount.pop_back();
            const std::wstring name = currency_of(small(token));
            if (name.empty() || !is_amount(amount)) return {};
            out.push_back({name, amount});
            at = next;
        }
        return out;
    }
    if (!is_amount(value)) return {};
    if (path.find(".Player_" + std::to_string(1 - me()) + ".") != std::string::npos) return {};  // the other player's, after a fight
    for (const auto& [end, name] : {std::pair{"wallet.coinText", L"Koins"}, std::pair{"wallet.soulText", L"Soul Fragments"}, std::pair{"wallet.heartText", L"Hearts"},
                                    std::pair{"Wallet.Koins.text", L"Koins"}, std::pair{"Wallet.Souls.text", L"Soul Fragments"}, std::pair{"Wallet.Chunks.text", L"Hearts"}})
        if (ends_with(path, end)) return {{name, value}};
    if (find_fragment(path, "wallet.Currency#.text.text") != path.size()) return {};
    const auto icon = m.labels.find(parent(parent(path)) + ".icon");
    const std::wstring name = icon == m.labels.end() ? std::wstring() : currency_of(icon->second);
    if (name.empty()) return {};
    return {{name, value}};
}

// `path`: a text, or the picture beside it. The game sets the picture first.
void Reader::learn_wallet(const Movie& m, const std::string& path) {
    if (path.find("allet") == std::string::npos) return;
    for (const auto& [name, amount] : wallet_amounts(m, leaf(path) == "icon" ? parent(path) + ".text.text" : path)) wallet_[name] = amount;
}

// First what the page shows now, then what was last seen of the others.
std::wstring Reader::currency() const {
    std::map<std::wstring, std::wstring> shown;
    for (const auto& [id, m] : movies_)
        for (const auto& [path, text] : m.texts)
            if (path.find("allet") != std::string::npos && is_shown(m, path))
                for (const auto& [name, amount] : wallet_amounts(m, path)) shown[name] = amount;
    std::wstring now, before;
    for (const wchar_t* name : kOrder) {
        const auto here = std::as_const(shown).find(name), known = wallet_.find(name);
        if (here == shown.end() && known == wallet_.end()) continue;
        std::wstring& line = here != shown.end() ? now : before;
        line += (line.empty() ? L"" : L", ") + (here != shown.end() ? here->second : known->second) + L" " + name;
    }
    if (before.empty()) return now;
    return now.empty() ? L"Last seen: " + before : now + L". Last seen: " + before;
}

}  // namespace mka
