#include "extra_repros.h"
#define GAC_HEADER_USE_NAMESPACE
#include <GacUI.h>
#include <GacUI.Windows.h>
#include <Skins/DarkSkin/DarkSkin.h>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <stdexcept>
#include <vector>
#include <exception>
#include <system_error>
#include <thread>
#include <type_traits>

std::wstring mode;
int result = 0;
class ReproSkin final : public Object, public IGuiPlugin {
	public:
	GUI_PLUGIN_NAME(ReproSkin) { GUI_PLUGIN_DEPEND(GacGen_DarkSkinResourceLoader); }
	void Load(bool, bool) override { RegisterTheme(Ptr(new darkskin::Theme)); }
	void Unload(bool, bool) override {}
};
GUI_REGISTER_PLUGIN(ReproSkin)

int NestedDelay() {
	SharedAsyncService service;
	std::vector<int> order;
	int calls = 0;
	auto delay = service.DelayExecuteInMainThread([&] { ++calls; order.push_back(2); }, 0);
	service.InvokeInMainThread(nullptr, [&] {
		order.push_back(1);
		service.ExecuteAsyncTasks();
		std::printf("inside_nested delayed_calls=%d status=%d\n", calls, static_cast<int>(delay->GetStatus()));
		order.push_back(3);
	});
	service.ExecuteAsyncTasks();
	service.ExecuteAsyncTasks();
	std::printf("order=");
	for (auto item : order) std::printf("%d", item);
	std::printf(" delayed_calls=%d expected_order=123\n", calls);
	return order == std::vector<int>{1, 2, 3} && calls == 1 ? 0 : 2;
}

void ComboClear() {
	auto *items = new GuiTextList(theme::ThemeName::TextList);
	auto combo = std::make_unique<GuiComboBoxListControl>(theme::ThemeName::ComboBox, items);
	items->GetItems().Add(Ptr(new list::TextItem(L"entry")));
	combo->SetSelectedIndex(0);
	std::printf("before selected=%lld\n", static_cast<long long>(combo->GetSelectedIndex()));
	combo->SetSelectedIndex(-1);
	std::printf("after selected=%lld expected=-1\n", static_cast<long long>(combo->GetSelectedIndex()));
	result = combo->GetSelectedIndex() == -1 ? 0 : 2;
}

void Extent() {
	GuiWindow window(theme::ThemeName::Window);
	auto *native = window.GetNativeWindow();
	auto device = native->Convert(Size(634, 419));
	auto roundtrip = native->Convert(device);
	auto scale = native->Convert(Size(96, 96));
	std::printf("dpi=%lld,%lld requested=634,419 device=%lld,%lld roundtrip=%lld,%lld\n",
				static_cast<long long>(scale.x.value), static_cast<long long>(scale.y.value),
				static_cast<long long>(device.x.value), static_cast<long long>(device.y.value),
				static_cast<long long>(roundtrip.x), static_cast<long long>(roundtrip.y));
	result = roundtrip.x >= 634 && roundtrip.y >= 419 ? 0 : 2;
}
// Build a path of a fixed total length so the probe does not depend on the
// checkout location. FilePath::Initialize still uses fixed MAX_PATH buffers.
int LongPath() {
	auto base = std::filesystem::current_path();
	constexpr std::size_t target = 380;
	auto probe = base / std::wstring(60, L'a') / std::wstring(60, L'a') / std::wstring(60, L'a') / L"sample.txt";
	auto padding = target > probe.native().size() ? target - probe.native().size() : 0;
	auto path = base / (std::wstring(60 + padding, L'a')) / std::wstring(60, L'a') / std::wstring(60, L'a') / L"sample.txt";
	std::printf("input_length=%zu exceeds_MAX_PATH=%d\n", path.native().size(), path.native().size() > MAX_PATH);
	try {
		vl::filesystem::FilePath sdk(path.c_str());
		bool complete = sdk.GetFullPath().Length() == static_cast<vint>(path.native().size());
		std::printf("constructed complete=%d\n", complete);
		return complete ? 0 : 2;
	}
	catch (vl::ArgumentException const& error) {
		std::wprintf(L"ArgumentException: %ls\n", error.Message().Buffer());
		return 2;
	}
}

void AltShortcut() {
	GuiWindow window(theme::ThemeName::Window);
	int shortcutCalls = 0;
	int mnemonicCalls = 0;
	auto *button = new GuiButton(theme::ThemeName::Button);
	button->SetAlt(L"A");
	button->Clicked.AttachLambda([&](auto *, auto&) { ++mnemonicCalls; });
	window.AddChild(button);
	window.SetShortcutKeyManager(new GuiShortcutKeyManager());
	auto *key = window.GetShortcutKeyManager()->CreateShortcutIfNotExist(false, false, true, false, VKEY::KEY_A);
	key->Executed.AttachLambda([&](auto *, auto&) { ++shortcutCalls; });
	window.ShowDeactivated();
	window.ForceCalculateSizeImmediately();
	IoCommandState state;
	auto queued = windows::RunIOCommandOnWindowsNativeWindow(&state, window.GetNativeWindow(), L"!KeyPress:Alt+A");
	if (queued != L"Queued") throw std::runtime_error("Alt IO command rejected");
	auto *async = dynamic_cast<SharedAsyncService *>(GetCurrentController()->AsyncService());
	async->ExecuteAsyncTasks();
	std::printf("shortcut_calls=%d mnemonic_calls=%d expected_shortcut_calls=1\n", shortcutCalls, mnemonicCalls);
	result = shortcutCalls == 1 && mnemonicCalls == 0 ? 0 : 2;
}

void MarkerGeometry() {
	GuiWindow window(theme::ThemeName::Window);
	auto *manager = GetGuiGraphicsResourceManager();
	auto *target = manager->GetRenderTarget(window.GetNativeWindow());
	const WString text = L"\U0001F469\u200D\U0001F4BB \u2764\uFE0F";
	auto paragraph = manager->GetLayoutProvider()->CreateParagraph(text, target, nullptr);
	paragraph->SetFont(0, text.Length(), L"Segoe UI Emoji");
	paragraph->SetSize(0, text.Length(), 24);
	paragraph->SetMaxWidth(400);
	for (vint position = 0; position <= text.Length(); ++position) {
		auto bounds = paragraph->GetCaretBounds(position, false);
		std::printf("utf16_position=%lld valid=%d bounds=%lld,%lld,%lld,%lld\n",
					static_cast<long long>(position), paragraph->IsValidCaret(position),
					static_cast<long long>(bounds.x1), static_cast<long long>(bounds.y1),
					static_cast<long long>(bounds.x2), static_cast<long long>(bounds.y2));
	}
	std::printf("capability_observation_only; invalid_cluster_positions_are_not_editor_carets\n");
}
void ComboEnter() {
	GuiWindow window(theme::ThemeName::Window);
	auto *items = new GuiTextList(theme::ThemeName::TextList);
	auto *combo = new GuiComboBoxListControl(theme::ThemeName::ComboBox, items);
	items->GetItems().Add(Ptr(new list::TextItem(L"entry")));
	window.AddChild(combo);
	combo->SetText(L"unmatched draft");
	window.SetClientSize(Size(400, 200));
	window.ShowDeactivated();
	window.ForceCalculateSizeImmediately();
	combo->SetSubMenuOpening(true);
	if (!window.GetGraphicsHost()->SetFocus(combo->GetFocusableComposition())) throw std::runtime_error("Cannot focus combo");
	std::printf("before popup_open=%d highlight=%lld text_length=%lld\n", combo->GetSubMenu()->GetOpening(),
				static_cast<long long>(items->GetSelectedItemIndex()), static_cast<long long>(combo->GetText().Length()));
	IoCommandState state;
	auto queued = windows::RunIOCommandOnWindowsNativeWindow(&state, window.GetNativeWindow(), L"!KeyPress:Enter");
	if (queued != L"Queued") throw std::runtime_error("Enter IO command rejected");
	dynamic_cast<SharedAsyncService *>(GetCurrentController()->AsyncService())->ExecuteAsyncTasks();
	std::printf("after popup_open=%d highlight=%lld text_length=%lld expected_text_length=15\n", combo->GetSubMenu()->GetOpening(),
				static_cast<long long>(items->GetSelectedItemIndex()), static_cast<long long>(combo->GetText().Length()));
	result = combo->GetText() == L"unmatched draft" ? 0 : 2;
}

class TooltipHost final : public GuiWindow {
	public:
	TooltipHost() : GuiWindow(theme::ThemeName::Window) {}
	void Move(GuiControl *control, Point point) { MoveIntoTooltipControl(control, point); }
	Ptr<INativeDelay> PendingOpen() const { return tooltipOpenDelay; }
};
void TooltipCancellation() {
	auto host = std::make_unique<TooltipHost>();
	auto *button = new GuiButton(theme::ThemeName::Button);
	auto *content = new GuiLabel(theme::ThemeName::Label);
	button->SetTooltipControl(content);
	host->AddChild(button);
	host->Move(button, Point(1, 1));
	auto delay = host->PendingOpen();
	if (!delay || delay->GetStatus() != INativeDelay::Pending) throw std::runtime_error("Tooltip open was not armed");
	host.reset();
	std::printf("after_host_destruction delay_status=%d expected_canceled=%d\n", static_cast<int>(delay->GetStatus()), static_cast<int>(INativeDelay::Canceled));
	result = delay->GetStatus() == INativeDelay::Canceled ? 0 : 2;
}
void GuiMain() {
	if (IsExtraRepro(mode)) {
		result = RunExtraRepro(mode);
		return;
	}
	if (mode == L"combo-clear")
		ComboClear();
	else if (mode == L"combo-enter")
		ComboEnter();
	else if (mode == L"tooltip-cancel")
		TooltipCancellation();
	else if (mode == L"alt-shortcut")
		AltShortcut();
	else if (mode == L"markers")
		MarkerGeometry();
	else if (mode == L"extent")
		Extent();
}
int wmain(int argc, wchar_t **argv) {
	if (argc != 2) return 64;
	mode = argv[1];
	if (mode == L"nested-delay") return NestedDelay();
	if (mode == L"long-path") return LongPath();
	if (mode == L"uia-quit") {
		windows::WindowsUIAutomationDispatcher dispatcher;
		PostQuitMessage(37);
		std::printf("posted WM_QUIT exit_code=37; entering stock dispatcher Stop\n");
		std::fflush(stdout);
		dispatcher.Stop();
		MSG message{};
		bool preserved = PeekMessageW(&message, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE) && message.message == WM_QUIT && message.wParam == 37;
		std::printf("stop_returned quit_preserved=%d\n", preserved);
		return preserved ? 0 : 2;
	}
	if (mode != L"combo-clear" && mode != L"extent" && mode != L"alt-shortcut" && mode != L"markers" && mode != L"combo-enter" && mode != L"tooltip-cancel" && !IsExtraRepro(mode)) return 64;
	auto name = L"GacuiIssueRepro_" + std::to_wstring(GetCurrentProcessId());
	std::unique_ptr<std::remove_pointer_t<HDESK>, decltype(&CloseDesktop)> desktop(
		CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr), &CloseDesktop);
	if (!desktop) throw std::system_error(GetLastError(), std::system_category(), "Create isolated desktop");
	std::exception_ptr error;
	int nativeExit = 0;
	std::jthread gui([&] {
		try {
			if (!SetThreadDesktop(desktop.get())) throw std::system_error(GetLastError(), std::system_category(), "Enter isolated desktop");
			nativeExit = SetupWindowsDirect2DRenderer();
		}
		catch (...) {
			error = std::current_exception();
		}
	});
	gui.join();
	if (!CloseDesktop(desktop.get())) throw std::system_error(GetLastError(), std::system_category(), "Close isolated desktop");
	desktop.release();
	if (error) std::rethrow_exception(error);
	return nativeExit != 0 ? nativeExit : result;
}