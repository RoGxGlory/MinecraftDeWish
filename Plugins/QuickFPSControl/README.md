# Quick FPS Control

Editor-only Unreal Engine 5 plugin that puts a Max FPS selector in the Level Editor
toolbar, next to the Play controls.

## Features

- Toolbar combo button showing the live cap: `FPS: Uncapped`, `FPS: 120`, ...
- Dropdown entries for **Uncapped**, **30**, **60**, **120**, **144**, and **240 FPS**.
- Custom integer cap with an editable spin box and **Apply** button.
- **Show FPS** checkbox that toggles the viewport `stat fps` overlay.
- Changes apply immediately through `t.MaxFPS`, in both the editor viewport and PIE.
- Uncapping uses `UEngine::bForceDisableFrameRateSmoothing`, the engine's transient
  override, so `bSmoothFrameRate` is never permanently modified.

The module is `Type: Editor` with `LoadingPhase: PostEngineInit`, so it is never
cooked into a packaged game.

## Install globally (all UE5 projects on this machine)

Copy the `QuickFPSControl` folder into the engine's plugin directory:

```text
<UE5 install>/Engine/Plugins/Marketplace/QuickFPSControl/
```

On this machine that is:

```text
D:\Developpement\UE_5.8\Engine\Plugins\Marketplace\QuickFPSControl\
```

`Engine/Plugins/Developer/` works too. Restart the editor after copying. The
`.uplugin` has `EnabledByDefault: true`, so it is enabled automatically. If it is
not, enable **Quick FPS Control** in **Edit > Plugins > Editor** and restart.

For a single project, place it in:

```text
<Project>/Plugins/QuickFPSControl/
```

This repository already contains it in `Plugins/QuickFPSControl/`.

## Usage

Click the `FPS: ...` button in the Level Editor Play toolbar:

- **Uncapped** sets `t.MaxFPS 0`.
- Preset entries set the matching cap.
- Enter a number in **Max FPS** and press Enter or click **Apply**.
- **Show FPS** toggles the viewport `stat fps` display.

`t.MaxFPS` is global, so the selected cap applies to the editor and to PIE sessions.

## Directory structure

```text
QuickFPSControl/
├── QuickFPSControl.uplugin
├── README.md
└── Source/
    └── QuickFPSControl/
        ├── QuickFPSControl.Build.cs
        ├── Public/
        │   └── QuickFPSControlModule.h
        └── Private/
            ├── QuickFPSControlModule.cpp
            ├── SQuickFPSControlComboButton.h
            └── SQuickFPSControlComboButton.cpp
```

## Compatibility note

The implementation and the `bForceDisableFrameRateSmoothing` call were verified
against Unreal Engine 5.8.2. On an older 5.x engine that does not expose that member,
replace the single assignment in `ApplySmoothingOverride` with a save/set/restore of
`GEngine->bSmoothFrameRate`.
