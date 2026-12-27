#include <CZ/Marco/Roles/MHelpTag.h>
#include <CZ/Marco/Nodes/MShadowDecorations.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/Marco/Private/MHelpTagPrivate.h>
#include <unordered_map>

using namespace CZ;

namespace
{
    struct Entry
    {
        CZWeak<AKNode> node; // To tell a node gone from another made at the same address
        std::function<MHelpTag::Tip()> tip;
    };

    std::unordered_map<const AKNode*, Entry> &Entries() noexcept
    {
        static auto *entries { new std::unordered_map<const AKNode*, Entry>() };
        return *entries;
    }

    // The node with a tag under the pointer (or the nearest parent of it with one)
    AKNode *TipNode(MHelpTag::Tip &tip) noexcept
    {
        auto &entries { Entries() };

        if (entries.empty())
            return nullptr;

        auto app { AKApp::Get() };
        AKScene *scene { app ? app->pointer().focus() : nullptr };
        AKNode *node { scene ? scene->pointerFocus() : nullptr };

        for (; node; node = node->parent())
        {
            const auto it { entries.find(node) };

            if (it == entries.end())
                continue;

            if (it->second.node.get() != node)
            {
                entries.erase(it);
                continue;
            }

            tip = it->second.tip();

            if (!tip.first.empty())
                return node;
        }

        return nullptr;
    }

    SkPoint LastPos { -1e9f, -1e9f };
    CZWeak<AKNode> LastNode;
}

void MHelpTag::Set(AKNode *node, std::string text, std::string shortcut) noexcept
{
    if (!node)
        return;

    if (text.empty())
    {
        Entries().erase(node);
        return;
    }

    SetDynamic(node, [tip = Tip { std::move(text), std::move(shortcut) }]{ return tip; });
}

void MHelpTag::SetDynamic(AKNode *node, std::function<Tip()> tip) noexcept
{
    if (node)
        Entries()[node] = { CZWeak<AKNode>(node), std::move(tip) };
}

MHelpTag &MHelpTag::Shared() noexcept
{
    static auto *tag { new MHelpTag() };
    return *tag;
}

void MHelpTagInput::PointerMoved() noexcept
{
    if (Entries().empty())
        return;

    MHelpTag::Tip tip;
    AKNode *node { TipNode(tip) };
    const SkPoint pos { AKApp::Get()->pointer().pos() };

    // A pen in the air is never completely still
    const SkScalar tolerance { AKApp::Get()->tablet().focus() ? 3.f : 0.f };

    if (node == LastNode.get() && SkPoint::Distance(pos, LastPos) <= tolerance)
        return;

    LastPos = pos;
    LastNode.reset(node);

    // A move: hidden, and shown once the pointer rests (if it's on one)
    if (!node)
        MHelpTag::Shared().hide();
    else
        MHelpTag::Shared().rest(*node, tip.first, tip.second);
}

void MHelpTagInput::Pressed() noexcept
{
    if (!Entries().empty())
        MHelpTag::Shared().hide();
}

void MHelpTagInput::Left() noexcept
{
    if (Entries().empty())
        return;

    LastNode.reset();
    MHelpTag::Shared().hide();
}

MHelpTag::MHelpTag() noexcept : MPopup(),
    m_label("", this),
    m_key("", this),
    m_timer([this](CZTimer *){ show(); })
{
    // Like the classic macOS help tags (and Logic Pro's): pale yellow, black text, a light shadow
    setBorderRadius(CZBorderRadius::Make(3));
    auto shadow { std::make_unique<MShadowDecorations>() };
    shadow->setRadius(8);
    shadow->setOffset({ 0, 2 });
    setDecorations(std::move(shadow));

    layout().setFlexDirection(YGFlexDirectionRow);
    layout().setAlignItems(YGAlignCenter);
    layout().setPadding(YGEdgeVertical, 3.f);
    layout().setPadding(YGEdgeHorizontal, 7.f);
    layout().setGap(YGGutterColumn, 8.f);

    const SkRegion empty;
    m_label.setPassive();
    m_key.setPassive();
    m_label.setFontSize(11.f);
    m_key.setFontSize(11.f);
    setColors(CZAdaptiveColor(DefaultFill, DefaultFill), CZAdaptiveColor(0xFF000000, 0xFF000000), CZAdaptiveColor(0x99000000, 0x99000000));

    // Never in the way: the pointer goes through it, and without a grab it gets no keyboard focus
    setCustomInputRegion(&empty);
    setConstraintAdjustment(SlideX | SlideY | FlipY);
}

void MHelpTag::setColors(CZAdaptiveColor fill, CZAdaptiveColor text, CZAdaptiveColor key) noexcept
{
    setColor(fill);
    m_label.setTextColor(text);
    m_key.setTextColor(key);
}

void MHelpTag::rest(const AKNode &node, const std::string &text, const std::string &shortcut) noexcept
{
    MSurface *window { node.scene() ? node.scene()->window() : nullptr };

    // A move: hidden until the pointer stays still again
    hide();

    if (!window || text.empty())
        return;

    const SkPoint p { AKApp::Get()->pointer().pos() };
    m_target = window;
    m_pos = SkIPoint::Make(Int32(p.x()) - window->worldRect().x(), Int32(p.y()) - window->worldRect().y());
    m_label.setText(text);
    m_key.setText(shortcut);
    m_key.setVisible(!shortcut.empty());
    m_timer.start(DelayMs);
}

void MHelpTag::hide() noexcept
{
    m_timer.stop();

    if (mapped())
        setMapped(false);
}

void MHelpTag::show() noexcept
{
    MSurface *window { m_target.get() };

    if (!window || !window->mapped())
        return;

    setParent(window);
    layout().setWidthAuto();
    layout().setHeightAuto();
    setAnchorRect(SkIRect::MakeXYWH(m_pos.x(), m_pos.y(), 1, 1));
    setAnchor(Anchor::TopLeft);
    setGravity(Gravity::BottomRight);
    setOffset(0, OffsetY);
    setGrab(nullptr);
    setMapped(true);
}
