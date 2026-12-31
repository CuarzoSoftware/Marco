# 1. Marco and Kay in Five Minutes {#marco_tutorial_01_page}

An app uses two libraries, each with its own prefix:

- **Marco** (`M`) talks to the desktop: it opens windows, menus and popups, receives the mouse and
  the keyboard, and handles the clipboard and drag and drop.
- **Kay** (`AK`) is what goes inside a window: texts, buttons, lists, and where each one is placed.

Everything is in the `CZ` namespace.

## Surfaces

A **surface** is something an app shows on the screen. Each kind has a class, for example:

| Class | What it is |
|---|---|
| CZ::MToplevel | A window |
| CZ::MDialog | A dialog attached to a window |
| CZ::MMenu | A menu |
| CZ::MPopover | A panel of controls that pops up from a button |
| CZ::MLayerSurface | A dock, a panel or a wallpaper |

Surfaces start hidden. They're shown with @ref CZ::MSurface::setMapped() "setMapped(true)".

## Nodes

What's inside a surface is a tree of **nodes** (CZ::AKNode), like the elements of a web page. The app of
this tutorial looks like this:

```text
Window
├── Sidebar
│   └── List of themes
└── Content
    ├── Header
    │   ├── Title
    │   └── Search field
    └── Grid of icons
```

The last parameter of a node's constructor is its **parent**. Children are drawn over their parent, and
in order: the last one is on top.

## Layout

You don't give nodes a position. You describe how a parent arranges its children, and it's calculated
again each time the window changes size. It's CSS's **flexbox**, implemented by
[Yoga](https://www.yogalayout.dev), and it's set with CZ::AKNode::layout(). Four rules are enough to start:

- A node places its children in a **column** (the default) or in a **row**.
- `setWidth()` and `setHeight()` set a fixed size.
- `setFlex(1.f)` takes all the free space.
- `setAlignItems()` and `setJustifyContent()` align the children.

## Signals and Events

There are two ways to know that something happened:

- **Signals** (CZ::CZSignal), for what a component tells others, e.g. "the text changed". You
  *subscribe* a function to them.
- **Virtual methods**, for the input of a node, e.g. `pointerButtonEvent()`. You *override* them in
  your own class.

## The Event Loop

An app spends most of its time asleep. When something happens, it wakes up, calls your code, draws again
only what changed, and goes back to sleep. That's why your functions should return quickly: while one is
running, the window can't respond.

Next: @ref marco_tutorial_02_page
