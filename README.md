# GacUI issue reproductions

Standalone reproductions originally recorded for twelve defects and two capability
requests in **GacUI 1.5.1.0** (`vczh-libraries/Release`, release commit
`51725e7ba9ffccbc2f7ad27c000db29f3b8fc542`). Each reproduction links the
**unmodified** `Import` sources: no patched SDK copy, no application code.

Each mode below states the required contract and the observed result, so a mode
name is usually all an upstream issue needs to reference.

## Status as of GacUI 1.5.2.1 (2026-11-29)

Current upstream baseline: **1.5.2.1**,
[`95c67421`](https://github.com/vczh-libraries/Release/tree/95c674217fcf9767a96d522558ab86a61eae7ccf).
The original 1.5.1.0 failures below remain historical evidence, not the current
status. The table uses this README's mode numbers, not upstream issue numbering.
Only **unmodified upstream** results count as fixes; application-local
adaptations are excluded.

| # | Mode | Status in stock 1.5.2.1 | First release containing the fix | Evidence / scope |
| --- | --- | --- | --- | --- |
| 1 | `nested-delay` | Open | — | Exit 2; nested dispatch still produces order `132`, not `123`. |
| 2 | `combo-clear` | Open | — | Exit 2; selection remains 0 after setting -1. |
| 3 | `combo-enter` | Open | — | Exit 2; unmatched draft length still changes from 15 to 0. |
| 4 | `extent` | Open | — | Exit 2 at native DPI 120; round trip is `633 × 418` for requested `634 × 419`. |
| 5 | `long-path` | Open (limit request) | — | Exit 2; 380-character input still throws `ArgumentException`. |
| 6 | `alt-shortcut` | Open (priority request) | — | Exit 2; mnemonic runs once, shortcut never runs. |
| 7 | `tooltip-cancel` | Fixed for the retained open-delay contract | **1.5.2.1** | Three runs: `Canceled (3)`, exit 0; 1.5.2.0: `Pending (0)`, exit 2. |
| 8 | `tooltip-lifetime` | Fixed for the retained lifetime-delay contract | **1.5.2.1** | Three runs: `Canceled (3)`, exit 0; 1.5.2.0: `Pending (0)`, exit 2. |
| 9 | `tooltip-detach` | Fixed for clearing borrowed placement | **1.5.1.1** | Exit 0; `popupType=-1` and placement owner revoked. First tagged source fix is 1.5.1.1, not 1.5.1.2 or 1.5.2.1. |
| 10 | `tooltip-refit` | Open | — | Exit 2; `612 × 21` remains unchanged for short content with minimum `22 × 22`. |
| 11 | `tooltip-reuse` | Open; now faults in this scenario | — | CDB records second-chance `0xc0000005` in `GuiApplication::CloseOwnedPopups` during owner destruction after native tooltip retirement. |
| 12 | `picker-absolute` | Fixed for canonical absolute input | **1.5.1.2** | Exit 0; relative and canonical absolute input accepted, zero error messages. Broader path normalization is not covered by this fix. |

First fixed versions come from the earliest release tags containing the actual
source change, not from the date of the latest successful run:

- [`056ff4fe`](https://github.com/vczh-libraries/Release/commit/056ff4febefa2160240ad6f8b24026dd965e126a),
  first in **1.5.1.1**: `SetTemporaryContentControl(nullptr)` sets
  `popupType=-1`. The additional tooltip-destructor detach is in 1.5.2.1.
- [`4354ed58`](https://github.com/vczh-libraries/Release/commit/4354ed587e51b6303f532763ce5c0b4c22955b10),
  first in **1.5.1.2**: `TryConfirm` checks `FilePath::IsAbsolutePath`
  before joining the remembered directory. This is the canonical-input fix;
  normalization, root and separator variants need separate acceptance.
- [`7e3519ed`](https://github.com/vczh-libraries/Release/commit/7e3519ed8b3aada249e072dd73b36af3ee1172ac),
  first in **1.5.2.1**: host destruction cancels the retained open/lifetime
  handles, and delayed callbacks check disposal. **The mouse-leave close delay
  still drops its returned handle.** Disposal guards are not explicit
  cancellation of that untracked handle; the wider tooltip lifetime/retirement
  issue must not be closed wholesale.

| Additional probe / capability | Status in stock 1.5.2.1 | Fixed version / evidence |
| --- | --- | --- |
| `picker-lifetime` | Open, source-confirmed | No fixed version. Generated picker code still attaches model-event handlers without owning their detach tokens. The historical crash is retained; this upgrade did not rerun the crash probe. |
| `uia-quit` | Open, source-confirmed | No fixed version. Both `PeekMessage` loops in `WindowsUIAutomationDispatcher::Stop` still cast/dereference `lParam` without rejecting `WM_QUIT`. The 1.5.2.1 UIA theme-lifecycle rewrite is not this fix; no new crash run is claimed. |
| `tooltip-child-uaf`, `tooltip-owner-uaf`, `tooltip-close-uaf` | No crash reproduced in the recorded scenarios | Completion markers observed with no second-chance fault or timeout. These probes also did not crash on 1.5.1.0, so their success alone cannot date or prove a fix. |
| `markers` | Capability boundary; not revalidated | No fixed version established. The 1.5.1.0 shaping-cluster observation remains historical; 1.5.2.1 remote-renderer caret changes do not establish native Direct2D per-occurrence marker support. |

The portable [release-status evidence](evidence/2026-11-29-release-status.json)
records existing SDK-upgrade receipts, exact SDK/reproduction revisions,
executable hashes, process results and selected stdout observations. The same
reproduction sources (`8dc3f451`) were used for the 1.5.2.0/1.5.2.1 comparison.
Earliest tag inclusion is **source evidence**, not a claim that every intermediate
release was run. No native tests were rerun just for this documentation update.
The first CDB callback run lacked target stdout; its capture-corrected diagnostic
replay is listed separately. Debugger exit 0 is not a target pass: target exit
codes remain unknown, and completion markers/faults are evaluated separately.

## Build

Windows x64, MSVC, CMake 3.25 or newer, and a GacUI Release checkout:

```powershell
git clone --branch 1.5.2.1 --depth 1 https://github.com/vczh-libraries/Release sdk
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DGACUI_IMPORT_DIR="$PWD/sdk/Import"
cmake --build build --config RelWithDebInfo --parallel 3
```

`GACUI_IMPORT_DIR` must be the `Import` directory of that checkout; it defaults
to `vendor/gacui/Import` if the sources are vendored instead. Use branch
`1.5.1.0` instead to reproduce the original baseline failures.

## Run

```powershell
# Run in PowerShell 7, from the repository root.
./run.ps1 -SdkDir sdk -Modes @(
    'nested-delay', 'combo-clear', 'combo-enter', 'extent', 'long-path',
    'alt-shortcut', 'tooltip-cancel', 'tooltip-lifetime', 'tooltip-detach',
    'tooltip-refit', 'picker-absolute', 'markers'
)
```

`tooltip-reuse` is deliberately omitted above: on 1.5.2.1 it crashes and must
use the supervised CDB workflow below. It remains in the runner's historical
default set, so **do not omit `-Modes` when checking 1.5.2.1**.

The runner launches each mode once with a non-resettable 20-second process
limit. Timeout cleanup has a separate five-second exit deadline, records any
cleanup failure, and never clears the original timeout. Missing exit codes stay
null and fail collection validation. Receipts, stdout and stderr are written to
`build/artifacts/<guid>/` and include the SDK commit, executable SHA256, exit
codes and timeout state.

`exit 2` means "the required contract was not met" (the bug is present); a fixed
SDK returns `0`. `markers` returns `0` for a completed capability observation.
A missing report is never treated as success. The runner itself accepts both
0 and 2 as collected outcomes; a successful runner does not mean all contracts
passed.

The **original 1.5.1.0 baseline** was verified on Windows x64, MSVC,
RelWithDebInfo, actual native DPI 120. The
collected results are kept in [evidence/2026-10-28-receipt.json](evidence/2026-10-28-receipt.json)
(all twelve defect modes `2`, `markers` `0`, no timeouts) and
[evidence/2026-10-28-cdb-probes.json](evidence/2026-10-28-cdb-probes.json)
(`picker-lifetime` faulted and produced a dump; the three tooltip probes did not).

## Original 1.5.1.0 defect reproductions

The original default runner covers ten upstream issues through twelve defect
modes; tooltip delay and fit/reuse contracts each need a pair. The file-picker
subscription leak and UIA shutdown crash use debugger-only probes because they
fault the process. On 1.5.2.1, also run `tooltip-reuse` under CDB as noted above.
"Kind" separates a crash or lifetime violation from a wrong-but-safe result and
from a priority/limit request.

| # | Mode | Kind | Minimal action | Observed in 1.5.1.0 | Required contract |
| --- | --- | --- | --- | --- | --- |
| 1 | `nested-delay` | wrong result | Queue one due delay and one ordinary callback; the callback drains the same `SharedAsyncService` recursively. | Nested callback sees zero timer calls; order `132` instead of `123`; exit 2. | A due delayed callback must be reachable from a nested dispatch, and must stay cancelable until it actually runs. |
| 2 | `combo-clear` | wrong result (API gap) | Add one text-list item, select index 0, then call `SetSelectedIndex(-1)`. | Selection remains `0`; exit 2. | The public setter must reach the same "no selection" state the control already uses internally (`-1`). |
| 3 | `combo-enter` | wrong result (data loss) | Open a real combo popup with no highlighted item and an unmatched draft, focus the combo, send public SDK IO Enter. | Draft text length `15 → 0`; exit 2. | Enter without a highlighted item must keep the user's text. |
| 4 | `extent` | wrong result | Convert logical extent `634 × 419` to native and back through the real `INativeWindow`. | At 120 DPI: `792 × 523` native, then `633 × 418` logical; exit 2. | Round-trip conversion must not fall below the requested content minimum. |
| 5 | `long-path` | limit request | Construct `vl::filesystem::FilePath` from a checkout-relative name padded to a fixed 380 characters; no file is created. | Input exceeds `MAX_PATH` and throws `ArgumentException: The path is illegal.`; exit 2. | Path initialization must not depend on a fixed `MAX_PATH` buffer. This does not test UNC or device paths. |
| 6 | `alt-shortcut` | priority request | Register a button mnemonic `A` and a shortcut `Alt+A`, then send `!KeyPress:Alt+A`. | Mnemonic called once, shortcut never called; exit 2. | A registered `Alt` shortcut must be able to win over a control mnemonic, or the conflict must be explicitly rejected when the shortcut is registered. |
| 7 | `tooltip-cancel` | lifetime | Arm the SDK host's tooltip-open delay using a small derived accessor, destroy the host, inspect the retained delay handle. | Status stays `Pending (0)` instead of `Canceled (3)`; exit 2. | A pending tooltip callback must not outlive the host and control it borrows. |
| 8 | `tooltip-lifetime` | lifetime | Open a tooltip, then destroy its host while the lifetime close delay is pending. | Status stays `Pending (0)`; exit 2. | Same contract for the lifetime close delay. This probe does not itself execute the dangling callback. |
| 9 | `tooltip-detach` | lifetime | Show a `GuiTooltip` with borrowed content, clear the content with `SetTemporaryContentControl(nullptr)`, then inspect the placement state. | `content_detached=1`, but `popupType` remains `3` and the placement owner is still cached; exit 2. | Clearing the content must revoke the borrowed placement owner; otherwise a queued native close can still position the popup against a destroyed control. |
| 10 | `tooltip-refit` | wrong result | Show a wide tooltip, replace the content with one character, force layout and tick the real timer. | `612 × 21` stays `612 × 21` while the content minimum is `22 × 22`; exit 2. | `GlobalTimer` must re-fit the client size to the current content instead of re-applying the current size (the render path only grows). |
| 11 | `tooltip-reuse` | wrong result | Retire a shared tooltip's native window, destroy its owner window, create a new window at the same address, then display a tooltip. | `old_cache_retired=0`, `replacement_native_live=0`; exit 2. | The cached shared tooltip must be recreated whenever its native window is gone, not keyed on owner address equality alone. |
| 12 | `picker-absolute` | wrong result | Open the real SDK picker through `FakeDialogService` in a remembered directory, confirm a relative name, then confirm an absolute name. | Relative accepted; absolute rejected with one error message (`absolute_accepted=0`, `error_messages=1`); exit 2. | `FileDialogViewModel::TryConfirm` must not concatenate absolute user input onto the remembered directory. |

`markers` is not a defect mode: it asks the real Direct2D paragraph provider to
shape `👩‍💻 ❤️` and enumerates source UTF-16 positions. Positions inside a shaping
cluster are invalid carets with empty rectangles. That is a capability boundary
for per-occurrence marker hit regions, not an invalid-caret bug.

Renderer modes create a dedicated non-input desktop in their own process and
never switch the user's input desktop. Alt and Enter use SDK IO directed at the
owned native window; no global keyboard/mouse injection or clipboard is used.
No screenshots, physical input, IME, multi-monitor, other DPI or non-Windows
acceptance is claimed.

## Origin

The UIA shutdown defect was introduced by upstream
`be3f6bd7a836b5487b8d9ebae447aebc47562504`. DPI extent truncation is present in
upstream `10c1178920acb29f7e2bd3711fb387df9876be59`. The unconditional picker
join is present since `f1a46d0fe15a0f33f715ebea18f3fb8393cf59ae`; the older
selected-folder callback also dates from that commit, and the loading-files
callback from `17636c02d1cc0b8dfd8ba892bbab262fa3aaa3ff`. The remaining rows are
present in both 1.5.0.0 (`1351fc7f`) and 1.5.1.0; they were compared rather than
bisected.

## Why these are defects and not design choices

This diagnosis describes the original 1.5.1.0 baseline. Use the current status
tables above for subsequent fixes and remaining limitations.

- `nested-delay`: 1.5.1.0 already re-checks ordinary task items under the lock so
a nested loop can run them (`ExecuteAsyncTasks`, task loop), but the delay loop
still removes and marks every due item as `Executing` before callbacks run. The
same contract is applied inconsistently within one function, and `Executing`
also makes `Cancel()` fail.
- `combo-clear`: `-1` is the control's own no-selection state — `OnItemModified`
calls `DisplaySelectedContent(-1)` and `GetSelectedItem` tests `selectedIndex != -1`
— but the public setter is the only way to reach it and silently ignores `-1`.
- `combo-enter`: `DisplaySelectedContent(-1)` calls `SetText(L"")`; Return is the
only key path that feeds a `-1` index into it, so pressing Enter is the sole
way to erase a user draft.
- `extent`: both conversions truncate (`value * dpi / 96` and
`(vint)value * 96 / dpi`), so a 120-DPI round trip can end one logical pixel
below the requested minimum. The value is a minimum, so the conversion needs to
round outward, not toward zero.
- `tooltip-refit`: `GlobalTimer` re-applies the current client size while the
render path takes `max(current, content minimum)`, so content that shrinks can
never shrink the window; the same tooltip is shared by every control of a
window.
- `tooltip-detach`/`tooltip-cancel`/`tooltip-lifetime`: the delays and the popup
capture raw `this`/owner pointers and are never cancelled when the borrower dies;
the mouse-leave close even drops its returned handle. Pending status after host
destruction is the observable proof that the callback can still run.
- `tooltip-reuse`: the shared-tooltip cache compares only the owner window
address. A recycled address therefore reuses a control whose native window was
retired, and the next display gets no live popup.
- `picker-absolute`: `TryConfirm` feeds user selection text through
`FilePath::operator/`, whose Windows implementation appends unless the left side
is a root. Absolute user input is valid in a file-name box, so it must replace
the remembered directory.
- `picker-lifetime`: the two model-event handler tokens are created without a
detach component, so a destroyed picker stays subscribed; the crash is inside
that stale handler call.
- `uia-quit`: `Stop` removes messages by filter only and casts `lParam` without
checking `message.message` against the idle/queue ids, so a `WM_QUIT` in the
same queue is dereferenced as a request pointer.
- Requests rather than regressions: `long-path` fails in a fixed buffer while the
same class already normalizes delimiters with a dynamic array; `alt-shortcut`
exposes an ordering policy that wins over a shortcut manager the SDK itself
advertises as supporting `alt` (`CreateShortcutInternal(..., alt, ...)`), making
a registered `Alt` shortcut unreachable whenever a mnemonic matches.

## Debugger-only probes

These modes may crash or execute dangling callbacks, so the runner never launches
them. Launch each under x64 CDB with `-G -cf <commands>` and a supervisor
deadline; never leave the debugger or its child running. The command file used
during verification was:

```text
sxd -c2 ".exr -1;kn 20;dv /t;.dump /m build/<mode>.dmp;q" av
sxd -c2 ".exr -1;kn 20;dv /t;.dump /m build/<mode>.dmp;q" eh
g
```

| Mode | Observed result in 1.5.1.0 |
| --- | --- |
| `uia-quit` | First- and second-chance `0xc0000005` at `WindowsUIAutomationDispatcher::Stop+0x85`, reading address 8. CDB locals show `message={msg=0x12, wp=0x25, lp=0}` and `request=nullptr`. Sequence: real dispatcher constructor, `PostQuitMessage(37)`, `Stop()`. |
| `picker-lifetime` | Access violation `0xc0000005` reading `0xffffffffffffffff` in the `IsLoadingFilesChanged` handler (`__vwsnf43_...FilePickerControl_Initialize_`), called from `FileDialogViewModel::RefreshFiles`' completion lambda through `SharedAsyncService::ExecuteAsyncTasks`. Sequence: create the real picker, start `RefreshFiles`, destroy the dialog, then drain the real worker. |
| `tooltip-child-uaf` | Executed the retained lifetime callback after deleting the child; callback returned, no access violation. Not evidence of a crash. |
| `tooltip-owner-uaf` | Executed the real tooltip timer after destroying the origin owner; returned, no access violation. Not evidence of a crash. |
| `tooltip-close-uaf` | Executed the queued mouse-leave close callback after deleting the owner it captured; returned, no access violation. The callback is queued without retaining its handle (`GacUI.cpp:2183-2186`), so the host cannot cancel it; that untracked-handle fact belongs to the tooltip-delay issue, not a separate
crash proof. |

These five modes remain accepted mode names but are excluded from the runner's
default set and `ValidateSet`. For 1.5.2.1, also use this debugger workflow for
`tooltip-reuse`; its current crash is recorded in the status table above.

## Coverage gaps

- The two picker modes capture the real view model by throwing a private
exception out of `CreateOpenFileDialog`; the harness keeps the model and dialog
alive. The `picker-lifetime` fault occurs later in the asynchronous completion,
not during that unwind. The native Windows file dialog is not used.
- Long paths cover `FilePath` construction only; opening a >260-character file
through the picker is not exercised.
- `tooltip-detach` observes the retained placement borrow; the crash observed in
the field was not reproduced in this process.
- Physical input, IME, other DPI scales, multi-monitor and non-Windows hosts are
not covered.
- On the original baseline, `tooltip-child-uaf`, `tooltip-owner-uaf` and
`tooltip-close-uaf` executed a dangling callback without faulting. Neither that
result nor the guarded 1.5.2.1 completions establish universal absence of UAF.

The sources follow the surrounding clang-format style; clang-tidy was run from a
separate Ninja compile database and reports only readability diagnostics.
