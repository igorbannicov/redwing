#include "ScorePrint.h"

#include "ScoreView.h"

namespace daw
{
namespace
{
constexpr int pageW = 2480, pageH = 3508, margin = 170;   // A4 at 300 dpi

// The theme colours the score view draws in, swapped for paper and put back
struct PaperColours
{
    juce::Colour savedInk = theme::ink, savedDim = theme::inkDim, savedBody = theme::bodyTop;
    PaperColours()
    {
        theme::ink = juce::Colours::black;
        theme::inkDim = juce::Colour (0xff666666);
        theme::bodyTop = juce::Colours::white;
    }
    ~PaperColours()
    {
        theme::ink = savedInk;
        theme::inkDim = savedDim;
        theme::bodyTop = savedBody;
    }
};

void writePdf (juce::MemoryOutputStream& pdf, const std::vector<juce::MemoryBlock>& jpegs)
{
    std::vector<juce::int64> offsets;
    auto begin = [&] { offsets.push_back (pdf.getPosition()); };
    auto text = [&] (const juce::String& s) { pdf.write (s.toRawUTF8(), s.getNumBytesAsUTF8()); };
    text ("%PDF-1.4\n");
    const int count = (int) jpegs.size();
    begin();
    text ("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    begin();
    juce::String kids;
    for (int i = 0; i < count; ++i)
        kids << (3 + 3 * i) << " 0 R ";
    text ("2 0 obj\n<< /Type /Pages /Kids [ " + kids + "] /Count " + juce::String (count) + " >>\nendobj\n");
    for (int i = 0; i < count; ++i)
    {
        const int page = 3 + 3 * i;
        begin();
        text (juce::String (page) + " 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /XObject << /Im0 " + juce::String (page + 2)
              + " 0 R >> >> /Contents " + juce::String (page + 1) + " 0 R >>\nendobj\n");
        const juce::String content = "q 595 0 0 842 0 0 cm /Im0 Do Q";
        begin();
        text (juce::String (page + 1) + " 0 obj\n<< /Length " + juce::String (content.length()) + " >>\nstream\n" + content + "\nendstream\nendobj\n");
        begin();
        text (juce::String (page + 2) + " 0 obj\n<< /Type /XObject /Subtype /Image /Width " + juce::String (pageW) + " /Height " + juce::String (pageH)
              + " /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length " + juce::String ((juce::int64) jpegs[(size_t) i].getSize()) + " >>\nstream\n");
        pdf.write (jpegs[(size_t) i].getData(), jpegs[(size_t) i].getSize());
        text ("\nendstream\nendobj\n");
    }
    const auto xref = pdf.getPosition();
    text ("xref\n0 " + juce::String ((int) offsets.size() + 1) + "\n0000000000 65535 f \n");
    for (auto o : offsets)
        text (juce::String::formatted ("%010lld 00000 n \n", (long long) o));
    text ("trailer\n<< /Size " + juce::String ((int) offsets.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + juce::String (xref) + "\n%%EOF\n");
}
}

juce::String writeScorePdf (AppState& app, const juce::Uuid& clip, const juce::File& dest, bool asTab)
{
    Track* owner = nullptr;
    auto* c = app.project.findClip (clip, &owner);
    if (c == nullptr || c->type != Clip::Type::midi)
        return TRANS ("Select a MIDI clip with notes first");

    PaperColours paper;
    const int lineW = asTab ? 850 : 1150;
    ScoreView view (app);
    view.forPrint (clip, lineW, asTab);
    if (view.score().bars.empty())
        return TRANS ("Select a MIDI clip with notes first");
    const auto starts = view.lineStarts();
    const float k = (float) (pageW - 2 * margin) / (float) lineW;
    const int lineH = (int) std::ceil ((float) view.getHeight() * k), gap = 50, titleH = 260;
    const juce::String title = (owner != nullptr ? owner->name : juce::String()) + (c->name.isNotEmpty() ? " - " + c->name : juce::String());

    std::vector<juce::MemoryBlock> jpegs;
    juce::Image page;
    int y = 0;
    auto finish = [&]
    {
        if (! page.isValid())
            return;
        {
            juce::Graphics g (page);   // the page number
            g.setColour (juce::Colour (0xff666666));
            g.setFont (juce::FontOptions (40.0f));
            g.drawText (juce::String ((int) jpegs.size() + 1), 0, pageH - margin, pageW, 80, juce::Justification::centred);
        }
        juce::MemoryOutputStream out;
        juce::JPEGImageFormat jpeg;
        jpeg.setQuality (0.92f);
        jpeg.writeImageToStream (page, out);
        jpegs.push_back (out.getMemoryBlock());
        page = {};
    };
    for (size_t i = 0; i < starts.size(); ++i)
    {
        if (page.isValid() && y + lineH > pageH - margin - 80)
            finish();
        if (! page.isValid())
        {
            page = juce::Image (juce::Image::RGB, pageW, pageH, true);
            juce::Graphics g (page);
            g.fillAll (juce::Colours::white);
            y = margin;
            if (jpegs.empty())
            {
                g.setColour (juce::Colours::black);
                g.setFont (juce::FontOptions (96.0f, juce::Font::bold));
                g.drawText (title, margin, y, pageW - 2 * margin, 120, juce::Justification::centred);
                y += titleH;
            }
        }
        view.showLine (starts[i], i + 1 < starts.size() ? starts[i + 1] : view.score().bars.size());
        const auto snap = view.createComponentSnapshot (view.getLocalBounds(), true, k);
        juce::Graphics g (page);
        g.drawImageAt (snap, margin, y);
        y += lineH + gap;
    }
    finish();

    juce::MemoryOutputStream pdf;
    writePdf (pdf, jpegs);
    if (! dest.replaceWithData (pdf.getData(), pdf.getDataSize()))
        return TRANS ("Cannot write ") + dest.getFileName();
    return {};
}

juce::String printScore (AppState& app, const juce::Uuid& clip, bool asTab)
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("redwing-score", ".pdf");
    if (auto error = writeScorePdf (app, clip, file, asTab); error.isNotEmpty())
        return error;
    juce::ChildProcess lp;
    if (! lp.start (juce::StringArray { "lp", file.getFullPathName() }))
    {
        file.deleteFile();
        return TRANS ("Printing needs the lp command (CUPS)");
    }
    const auto output = lp.readAllProcessOutput().trim();
    const bool ok = lp.waitForProcessToFinish (20000) && lp.getExitCode() == 0;
    file.deleteFile();   // lp has made its own copy
    if (! ok)
        return output.isNotEmpty() ? output : TRANS ("Printing failed");
    return {};
}
}
