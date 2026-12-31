#include <CZ/Marco/Roles/MEmojiPopover.h>
#include <CZ/AK/AKApp.h>
#include <CZ/AK/AKScene.h>
#include <CZ/AK/Nodes/AKCoreTextEditor.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZKeymap.h>
#include <algorithm>

using namespace CZ;

static constexpr Int32 Gap { 6 }; // To the caret

static MEmojiPopover *s_shared { nullptr }; // Never destroyed: a static's destructor would run after the MApp's

MEmojiPopover &MEmojiPopover::Shared() noexcept
{
    if (!s_shared)
        s_shared = new MEmojiPopover();

    return *s_shared;
}

MEmojiPopover::MEmojiPopover() noexcept
{
    picker.onDone.subscribe(this, [this]{ close(); });
    picker.onPicked.subscribe(this, [this](const std::string &emoji){
        if (m_editor)
        {
            m_inserting = true;
            m_editor->insert(emoji);
            m_inserting = false;
        }
    });

    // Also when its window closes it (e.g. a click on it)
    onMappedChanged.subscribe(this, [this]{
        if (mapped())
            m_opening = false;
        else if (!m_opening)
            released();
    });

    m_repeat.setCallback([this](CZTimer *timer){
        const auto keymap { CZCore::Get()->keymap() };

        if (!m_editor || !keymap || keymap->repeatRateMs() <= 0 || !keymap->pressedKeys().contains(m_key.code))
            return;

        m_key.isRepeat = true;
        timer->start(UInt32(keymap->repeatRateMs()));
        picker.key(m_key);
    });
}

void MEmojiPopover::show(AKCoreTextEditor &editor) noexcept
{
    MSurface *parent { editor.scene() ? editor.scene()->window() : nullptr };

    if (!parent || parent == this)
        return;

    released();
    setMapped(false);
    setParent(parent);
    m_editor.reset(&editor);
    editor.addFocusArea(rootNode()); // Clicks here don't end the editing

    // Another click or key changed the field, or it isn't edited anymore
    m_watcher = std::make_unique<CZObject>();
    const auto watch { [this](CZSignal<> &signal){
        signal.subscribe(m_watcher.get(), [this]{
            if (!m_inserting)
                close();
        });
    } };
    watch(editor.onSelectionChanged);
    watch(editor.onTextChanged);
    watch(editor.onEditingFinished);

    // In the parent's central node coordinates. The gap is part of it, not an offset: compositors may
    // not turn the offset around when it's shown above
    SkIRect rect { editor.caretWorldRect().roundOut() };
    rect.offset(-parent->worldRect().x(), -parent->worldRect().y());
    setAnchorRect(rect.makeOutset(0, Gap));
    setAnchor(Anchor::Bottom);
    setGravity(Gravity::Bottom);
    setConstraintAdjustment(SlideX | FlipY | SlideY);
    setOffset(SkIPoint::Make(0, 0));
    setGrab(nullptr);
    picker.reset();
    m_opening = true;
    setMapped(true);
}

void MEmojiPopover::close() noexcept
{
    m_opening = false;
    released();
    setMapped(false);
}

void MEmojiPopover::released() noexcept
{
    m_repeat.stop();
    m_watcher.reset();

    if (!m_editor)
        return;

    AKCoreTextEditor &editor { *m_editor };
    m_editor.reset();
    editor.removeFocusArea(rootNode());
}

bool MEmojiPopover::TakesKeys() noexcept
{
    // The keyboard is in its field's window, not in another one of the app
    return s_shared && s_shared->m_editor && s_shared->m_editor->editing() &&
        AKApp::Get()->keyboard().focus() == s_shared->m_editor->scene();
}

bool MEmojiPopover::TakeKey(const CZKeyboardKeyEvent &e) noexcept
{
    if (!e.isPressed || !TakesKeys())
        return false;

    MEmojiPopover &self { *s_shared };
    self.m_key = e;

    if (const auto keymap { CZCore::Get()->keymap() }; keymap && keymap->repeatRateMs() > 0)
        self.m_repeat.start(UInt32(std::max(1, keymap->repeatDelayMs())));

    self.picker.key(e);
    return true;
}
