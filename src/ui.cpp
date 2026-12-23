#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reborn {

void Ui::begin(Canvas& canvas, const Theme& theme, const UiInput& input) {
    canvas_ = &canvas;
    theme_ = &theme;
    input_ = input;
    last_ = std::move(parts_);
    parts_.clear();
    chosen_.clear();
    hint_.clear();
    adjustment_ = 0;
    if (!input.held) {
        dragged_.clear();
    }
    const auto current = [&]() -> const Part* {
        const auto found = std::find_if(last_.begin(), last_.end(), [&](const Part& part) { return part.id == focus_; });
        return found == last_.end() ? nullptr : &*found;
    };
    if (input.dx != 0 || input.dy != 0) {
        focusVisible_ = true;
        const Part* part = current();
        if (input.dx != 0 && part != nullptr && part->adjusts) {
            adjustment_ = input.dx;
        } else {
            move(input.dx, input.dy);
        }
        for (auto& [id, scroll] : scrolls_) {
            scroll.follow = true;
        }
    }
    if (!wanted_.empty()) {
        focus_ = std::exchange(wanted_, {});
    }
    if (input.select) {
        focusVisible_ = true;
        chosen_ = focus_;
    }
}

void Ui::end() {
    if (!hint_.empty()) {
        const float width = canvas_->textWidth(hint_, Face::semibold, 12) + 20;
        const Rect box{std::min(hintArea_.x + hintArea_.w / 2 - width / 2, canvas_->width() - width - 8),
                       hintArea_.y + hintArea_.h + 6, width, 26};
        canvas_->box(box, theme_->panelDark);
        canvas_->outline(box, theme_->line);
        canvas_->textIn(box, hint_, Face::semibold, 12, theme_->textStrong, Align::centre);
    }
    // The focus must always be on something that exists.
    if (std::none_of(parts_.begin(), parts_.end(), [&](const Part& part) { return part.id == focus_; }) &&
        wanted_.empty() && !parts_.empty()) {
        wanted_ = parts_.front().id;
    }
}

void Ui::focusFirstIn(const Rect& area) {
    const Part* first = nullptr;
    for (const Part& part : parts_) {
        if (area.contains(part.area.x + part.area.w / 2, part.area.y + part.area.h / 2) &&
            (first == nullptr || part.area.y < first->area.y - 2 ||
             (part.area.y < first->area.y + 2 && part.area.x < first->area.x))) {
            first = &part;
        }
    }
    if (first != nullptr) {
        wanted_ = first->id;
        focusVisible_ = true;
    }
}

bool Ui::hovered(const Rect& area) const {
    if (!input_.pointerInside || !area.contains(input_.x, input_.y)) {
        return false;
    }
    if (!scroll_.empty()) {
        return scrolls_.at(scroll_).area.contains(input_.x, input_.y);
    }
    return true;
}

bool Ui::part(const std::string& id, const Rect& area, bool adjusts) {
    parts_.push_back({id, area, adjusts, scroll_});
    if (hovered(area)) {
        if (input_.click) {
            focus_ = id;
            focusVisible_ = false;
            dragged_ = id;
            return true;
        }
    }
    return chosen_ == id;
}

void Ui::move(int dx, int dy) {
    const auto from = std::find_if(last_.begin(), last_.end(), [&](const Part& part) { return part.id == focus_; });
    if (from == last_.end()) {
        return;
    }
    const auto middle = [](const Rect& r) { return SDL_FPoint{r.x + r.w / 2, r.y + r.h / 2}; };
    const SDL_FPoint start = middle(from->area);
    const Part* best = nullptr;
    float bestCost = 0.0F;
    for (const Part& part : last_) {
        if (part.id == focus_) {
            continue;
        }
        const Rect& a = part.area;
        const Rect& f = from->area;
        const SDL_FPoint there = middle(a);
        // The way in the direction of the arrow, and how far aside.
        float ahead = 0.0F, aside = 0.0F;
        if (dx != 0) {
            ahead = dx > 0 ? a.x - (f.x + f.w) : f.x - (a.x + a.w);
            aside = std::max({0.0F, a.y - (f.y + f.h), f.y - (a.y + a.h)}) * 4 + std::abs(there.y - start.y) * 0.5F;
            if ((there.x - start.x) * static_cast<float>(dx) <= 1.0F || ahead < -4.0F) {
                continue;
            }
            if (a.y > f.y + f.h + 200 || a.y + a.h < f.y - 200) {
                continue;
            }
        } else {
            ahead = dy > 0 ? a.y - (f.y + f.h) : f.y - (a.y + a.h);
            aside = std::max({0.0F, a.x - (f.x + f.w), f.x - (a.x + a.w)}) * 3 + std::abs(there.x - start.x) * 0.15F;
            if ((there.y - start.y) * static_cast<float>(dy) <= 1.0F || ahead < -4.0F) {
                continue;
            }
        }
        const float cost = std::max(ahead, 0.0F) + aside;
        if (best == nullptr || cost < bestCost) {
            best = &part;
            bestCost = cost;
        }
    }
    if (best != nullptr) {
        focus_ = best->id;
    }
}

// --- Parts -----------------------------------------------------------------------------------------------

bool Ui::listItem(const std::string& id, const Rect& area, const std::string& title, const std::string& subtitle,
                  bool chosen, Icon icon, bool hasIcon) {
    const Theme& t = *theme_;
    const bool picked = part(id, area);
    const bool focus = focused(id) && focusVisible_;
    canvas_->box(area, chosen ? t.panelRaised : hovered(area) ? t.panel : t.panelDark);
    canvas_->outline(area, focus || chosen ? t.highlight : t.line, focus ? 2.5F : chosen ? 1.5F : 1.0F);
    canvas_->box({area.x + 13, area.y + 11, 5, area.h - 22}, chosen || focus ? t.accent : t.line);
    float x = area.x + 31;
    if (hasIcon) {
        canvas_->icon(icon, {x, area.y + area.h / 2 - 10, 20, 20}, chosen || focus ? t.highlight : t.textMuted);
        x += 31;
    }
    const float width = area.x + area.w - 10 - x;
    const Colour strong = chosen || focus ? t.textStrong : t.text;
    if (subtitle.empty()) {
        canvas_->textIn({x, area.y, width, area.h}, upper(title), Face::bold, 14, strong, Align::left, 0.9F);
    } else {
        canvas_->textIn({x, area.y + area.h / 2 - 20, width, 20}, upper(title), Face::bold, 15, strong, Align::left, 1.0F);
        canvas_->textIn({x, area.y + area.h / 2 + 2, width, 16}, upper(subtitle), Face::semibold, 10.5F, t.textMuted, Align::left, 0.7F);
    }
    return picked;
}

bool Ui::button(const std::string& id, const Rect& area, const std::string& label, bool strong, Icon icon, bool hasIcon) {
    const Theme& t = *theme_;
    const bool picked = part(id, area);
    const bool focus = focused(id) && focusVisible_;
    if (strong) {
        canvas_->box(area, hovered(area) || focus ? t.accentLine : t.accent);
        canvas_->box({area.x + 1, area.y + 1, area.w - 2, area.h - 2}, t.accent);
        canvas_->outline(area, t.accentLine);
    } else {
        canvas_->box(area, hovered(area) ? t.panelRaised : t.panelDark);
        canvas_->outline(area, t.line);
    }
    if (focus) {
        canvas_->outline({area.x - 4, area.y - 4, area.w + 8, area.h + 8}, t.highlight, 2.5F);
    }
    const float size = strong ? 16.0F : 13.0F;
    const Colour colour = strong ? t.onAccent : t.text;
    const std::string text = upper(label);
    const float width = canvas_->textWidth(text, Face::bold, size, 1.3F);
    const float iconSize = strong ? 24.0F : 18.0F;
    const float x = area.x + (area.w - width - (hasIcon ? iconSize + 9 : 0)) / 2;
    if (hasIcon) {
        canvas_->icon(icon, {x, area.y + (area.h - iconSize) / 2, iconSize, iconSize}, colour);
    }
    canvas_->textIn({x + (hasIcon ? iconSize + 9 : 0), area.y, width + 2, area.h}, text, Face::bold, size, colour, Align::left, 1.3F);
    return picked;
}

bool Ui::iconButton(const std::string& id, const Rect& area, Icon icon, bool chosen, const std::string& hint) {
    const Theme& t = *theme_;
    const bool picked = part(id, area);
    const bool focus = focused(id) && focusVisible_;
    canvas_->box(area, chosen ? t.highlight : hovered(area) ? t.panelRaised : faded(t.panel, 0.85F));
    canvas_->outline(area, focus ? t.highlight : t.line, focus ? 2.5F : 1.0F);
    canvas_->icon(icon, {area.x + area.w / 2 - 11, area.y + area.h / 2 - 11, 22, 22},
                  chosen ? t.onHighlight : focus ? t.highlight : t.text);
    if (focus || hovered(area)) {
        hint_ = hint;
        hintArea_ = area;
    }
    return picked;
}

float Ui::chipWidth(const std::string& label) const { return canvas_->textWidth(label, Face::semibold, 13) + 26; }

bool Ui::chip(const std::string& id, float x, float y, const std::string& label, bool chosen, float* width) {
    const Theme& t = *theme_;
    const Rect area{x, y, chipWidth(label), kChipHeight};
    const bool picked = part(id, area);
    const bool focus = focused(id) && focusVisible_;
    canvas_->box(area, chosen ? t.highlight : hovered(area) ? t.panelRaised : t.panel);
    canvas_->outline(area, chosen ? t.highlight : t.line);
    if (focus) {
        canvas_->outline({area.x - 3, area.y - 3, area.w + 6, area.h + 6}, t.textStrong, 2.0F);
    }
    canvas_->textIn(area, label, Face::semibold, 13, chosen ? t.onHighlight : t.text, Align::centre);
    if (width != nullptr) {
        *width = area.w;
    }
    return picked;
}

int Ui::slider(const std::string& id, const Rect& area, int value, int least, int most, int step, const std::string& unit) {
    const Theme& t = *theme_;
    const Rect bar{area.x + 8, area.y + area.h / 2 - 3, area.w - 82, 6};
    part(id, {area.x, area.y, area.w - 62, area.h}, true);
    const bool focus = focused(id) && focusVisible_;
    if (dragged_ == id && input_.held) {
        const float share = std::clamp((input_.x - bar.x) / bar.w, 0.0F, 1.0F);
        const float raw = static_cast<float>(least) + share * static_cast<float>(most - least);
        value = least + static_cast<int>(std::round((raw - static_cast<float>(least)) / static_cast<float>(step))) * step;
    }
    value = std::clamp(value + adjustment(id) * step, least, most);
    const float share = static_cast<float>(value - least) / static_cast<float>(std::max(1, most - least));
    canvas_->box(bar, t.line);
    canvas_->box({bar.x, bar.y, bar.w * share, bar.h}, t.accent);
    const Rect knob{bar.x + bar.w * share - 7, area.y + area.h / 2 - 10, 14, 20};
    canvas_->box(knob, focus ? t.highlight : t.textStrong);
    if (focus) {
        canvas_->outline({area.x - 3, area.y - 1, area.w - 56, area.h + 2}, t.textStrong, 2.0F);
    }
    canvas_->textIn({area.x + area.w - 60, area.y, 60, area.h}, std::to_string(value) + unit, Face::semibold, 13, t.text, Align::right);
    return value;
}

void Ui::label(float x, float y, const std::string& text) {
    canvas_->text(x, y + 11, upper(text), Face::bold, 11, theme_->textMuted, 1.0F);
}

float Ui::beginScroll(const std::string& id, const Rect& area, float contentHeight) {
    Scroll& scroll = scrolls_[id];
    scroll.area = area;
    scroll.content = contentHeight;
    if (area.contains(input_.x, input_.y)) {
        scroll.offset -= input_.wheel * 48;
    }
    if (scroll.follow) {
        scroll.follow = false;
        for (const Part& part : last_) {
            if (part.id == focus_ && part.scroll == id) {
                const float top = part.area.y - 26, bottom = part.area.y + part.area.h + 8;
                if (top < area.y) {
                    scroll.offset -= area.y - top;
                } else if (bottom > area.y + area.h) {
                    scroll.offset += bottom - area.y - area.h;
                }
            }
        }
    }
    scroll.offset = std::clamp(scroll.offset, 0.0F, std::max(0.0F, contentHeight - area.h));
    scroll_ = id;
    canvas_->clip({area.x - 5, area.y, area.w + 10, area.h});
    return area.y - scroll.offset;
}

void Ui::endScroll() {
    const Scroll& scroll = scrolls_[scroll_];
    canvas_->endClip();
    if (scroll.content > scroll.area.h + 1) {
        const float size = std::max(24.0F, scroll.area.h * scroll.area.h / scroll.content);
        const float way = (scroll.area.h - size) * scroll.offset / (scroll.content - scroll.area.h);
        canvas_->box({scroll.area.x + scroll.area.w + 8, scroll.area.y, 4, scroll.area.h}, theme_->panel);
        canvas_->box({scroll.area.x + scroll.area.w + 8, scroll.area.y + way, 4, size}, theme_->line);
    }
    scroll_.clear();
}

}  // namespace reborn
