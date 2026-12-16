// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "overlay.h"
#include <SDL3/SDL.h>
#include <string>
#include <vector>
// Online and free mode start from a copy of the story's saves (the game library makes it): they need one.
bool hasStorySave(const std::string& files);
// The launcher's home screen, for an installed game. choice() is empty until the player picked something.
class Home {
public:
    Home(std::string files, std::string assets, Overlay& overlay);
    ~Home();
    bool ready() const { return surface_ != nullptr; }
    void event(const SDL_Event& e);
    const std::string& choice() const { return choice_; } // story, sandbox, online or exit
private:
    struct Row { std::string title, value, help; float part = -1; }; // part: 0 .. 1 draws a level
    Row row(int setting) const;
    void move(int by); void side(int by); void press(); void back(); void draw(); void load(); void apply(); void page(int by); void restore(); void drawHome(Look& look); void drawSettings(Look& look); bool italian() const; int chosen() const;
    std::string files_, assets_, choice_; Overlay& overlay_; SDL_Surface* surface_ = nullptr; int at_ = 0, page_ = 0; bool settings_ = false, stickIdle_ = true, entrance_ = true;
    int value_[13]{}; bool saved_ = false; bool locked(int entry) const { return !saved_ && (entry == 1 || entry == 2); }
};
