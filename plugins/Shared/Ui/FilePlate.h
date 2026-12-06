#pragma once

#include "FileMenu.h"
#include "../Lang.h"

// The plate with the file an effect plays (Amp Sim's model, Cab Sim's impulse): its name, or "LOAD ..." in orange,
// and a hint (red: a warning). Click drops down the library the installer fills, a file from elsewhere is the last item.
class FilePlate : public CControl
{
public:
    struct Texts { std::string frame, load, hintLoaded, hintEmpty; Library::Kind library; int slot = 0; bool optional = false; };   // optional: the menu can clear it

    FilePlate (Effect& e, Texts t, Rect nameBox, Rect hintBox) : fx (e), texts (std::move (t)), nameArea (nameBox), hintArea (hintBox) {}

    std::function<std::string()> warning;   // non-empty: shown in red instead of the hint

    void Draw (Canvas& g) override
    {
        Hud::drawFrame (g, mRECT, Hud::orange, texts.frame);
        const auto file = fx.getFile (texts.slot);
        const auto loaded = ! file.empty();
        const auto name = loaded ? cx::fromPath (file.stem()) : texts.load;

        // The name shrinks to fit, down to 72 %
        auto f = Hud::font (18.0f, true, loaded ? Hud::text : Hud::orange, Align::Near);
        Rect m;
        if (const auto w = g.MeasureText (f, name.c_str(), m); w > nameArea.W())
            f.mSize *= std::max (0.72f, nameArea.W() / w);
        Hud::drawText (g, f, name.c_str(), nameArea);

        const auto warn = warning ? warning() : std::string();
        const auto hint = ! warn.empty() ? warn : loaded ? texts.hintLoaded : texts.hintEmpty;
        Hud::drawText (g, Hud::font (warn.empty() ? 13.0f : 14.0f, false, warn.empty() ? Hud::dim : Hud::warning, Align::Near), hint.c_str(), hintArea);
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void OnMouseOut() override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        CControl::OnMouseOut();
    }

    void OnMouseUp (float x, float y, const MouseMod&) override
    {
        if (! mRECT.Contains (x, y))
            return;
        const auto current = fx.getFile (texts.slot);
        const auto library = texts.library;
        menu = std::make_unique<ActionMenu>();
        menu->addLibrary (menu->root, library.folder, library.extensions, current, [this] (const fs::path& f) { load (f); });
        if (menu->root.NItems() > 0)
            menu->separator (menu->root);
        if (texts.optional && ! current.empty())
            menu->item (menu->root, tr ("None"), [this] { load ({}); });
        menu->item (menu->root, tr ("Choose file..."), [this, current, library]
        {
            std::error_code ec;
            fs::create_directories (library.folder, ec);
            const auto start = Library::contains (library.folder, current) ? current.parent_path() : library.folder;
            juce::String patterns;
            for (const auto& e : cx::split (library.extensions, ' '))
                patterns += (patterns.isEmpty() ? "*." : ";*.") + juce::String (e);
            chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 (texts.frame.c_str()), juce::File (juce::String (start.wstring().c_str())), patterns);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
            {
                if (c.getResult() != juce::File())
                    load (fs::path (c.getResult().getFullPathName().toWideCharPointer()));
            });
        });
        menu->show (*this, mRECT);
    }

protected:
    bool poll() override { return changed (shownFile, cx::fromPath (fx.getFile (texts.slot))) | (warning && changed (shownWarning, warning())); }

private:
    void load (const fs::path& file)
    {
        if (const auto error = fx.loadFile (file, texts.slot); ! error.empty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, juce::String::fromUTF8 (texts.frame.c_str()),
                                                    juce::String::fromUTF8 (tr (error).c_str()));
        SetDirty (false);
    }

    Effect& fx;
    Texts texts;
    Rect nameArea, hintArea;
    std::string shownFile, shownWarning;
    std::unique_ptr<ActionMenu> menu;
    std::unique_ptr<juce::FileChooser> chooser;
};
