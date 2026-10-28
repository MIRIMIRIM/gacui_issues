#define GAC_HEADER_USE_NAMESPACE
#include <GacUI.h>
#include <GacUI.Windows.h>
#include "extra_repros.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

class CapturedPicker final {};

class PickerFactory final : public FakeDialogService {
	protected:
	GuiWindow *CreateOpenFileDialog(Ptr<IFileDialogViewModel> model, const WString& initial) override {
		viewModel = model;
		dialog.reset(FakeDialogService::CreateOpenFileDialog(model, initial));
		throw CapturedPicker{};
	}

	public:
	Ptr<IFileDialogViewModel> viewModel;
	std::unique_ptr<GuiWindow> dialog;
	int errorMessages = 0;

	MessageBoxButtonsOutput ShowMessageBox(INativeWindow *, const WString&, const WString&,
										   MessageBoxButtonsInput, MessageBoxDefaultButton, MessageBoxIcons, MessageBoxModalOptions) override {
		++errorMessages;
		return SelectOK;
	}

	void Capture(const std::filesystem::path& directory) {
		collections::List<WString> selected;
		vint filter = 0;
		try {
			ShowFileDialog(nullptr, selected, filter, FileDialogOpen, WString::Empty, WString::Empty,
						   WString(directory.c_str()), WString::Empty, WString::Empty, FileDialogFileMustExist);
		}
		catch (CapturedPicker const&) {
			if (!viewModel || !dialog || !viewModel->GetSelectedFolder()) {
				throw std::runtime_error("SDK picker factory did not initialize the real model");
			}
			return;
		}
		throw std::runtime_error("SDK picker factory did not run");
	}
};

SharedAsyncService& ReproAsync() {
	auto *service = dynamic_cast<SharedAsyncService *>(GetCurrentController()->AsyncService());
	if (service == nullptr) throw std::runtime_error("Native async service unavailable");
	return *service;
}

void FinishFileEnumeration(IFileDialogViewModel& model) {
	auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
	while (model.GetIsLoadingFiles() && std::chrono::steady_clock::now() < deadline) {
		ReproAsync().ExecuteAsyncTasks();
		Sleep(1);
	}
	if (model.GetIsLoadingFiles()) throw std::runtime_error("File enumeration exceeded its fixed deadline");
}

std::filesystem::path PickerFixture() {
	auto directory = std::filesystem::absolute(std::filesystem::path(L"build") / L"picker-fixture" / L"remembered");
	std::filesystem::create_directories(directory);
	std::ofstream file(directory / L"sample.txt", std::ios::binary | std::ios::trunc);
	file.exceptions(std::ios::badbit | std::ios::failbit);
	file << "sample";
	file.close();
	return directory;
}

int PickerAbsolute() {
	auto directory = PickerFixture();
	PickerFactory factory;
	factory.Capture(directory);
	FinishFileEnumeration(*factory.viewModel.Obj());
	bool relative = factory.viewModel->TryConfirm(factory.dialog.get(), factory.viewModel->ParseDisplayString(L"sample.txt"));
	if (!relative || factory.errorMessages != 0) throw std::runtime_error("Relative picker control case failed");
	bool absolute = false;
	bool rejectedByPath = false;
	try {
		absolute = factory.viewModel->TryConfirm(factory.dialog.get(), factory.viewModel->ParseDisplayString(WString((directory / L"sample.txt").c_str())));
	}
	catch (vl::ArgumentException const& error) {
		rejectedByPath = true;
		std::wprintf(L"absolute_input_exception=%ls\n", error.Message().Buffer());
	}
	std::printf("real_sdk_factory=1 remembered_directory=1 relative_accepted=%d absolute_accepted=%d path_exception=%d error_messages=%d\n",
				static_cast<int>(relative), static_cast<int>(absolute), static_cast<int>(rejectedByPath), factory.errorMessages);
	std::fflush(stdout);
	return absolute && !rejectedByPath && factory.errorMessages == 0 ? 0 : 2;
}

int PickerLifetime() {
	auto directory = PickerFixture();
	PickerFactory factory;
	factory.Capture(directory);
	FinishFileEnumeration(*factory.viewModel.Obj());
	factory.viewModel->RefreshFiles();
	if (!factory.viewModel->GetIsLoadingFiles()) throw std::runtime_error("Refresh did not start");
	factory.dialog.reset();
	std::printf("picker_destroyed=1 refresh_pending=1; draining real worker completion\n");
	std::fflush(stdout);
	FinishFileEnumeration(*factory.viewModel.Obj());
	std::printf("worker_completion_returned=1 loading=%d\n", static_cast<int>(factory.viewModel->GetIsLoadingFiles()));
	return 0;
}

class ExtraTooltipHost final : public GuiWindow {
	public:
	ExtraTooltipHost() : GuiWindow(theme::ThemeName::Window) {}
	void Move(GuiControl *control, Point point) { MoveIntoTooltipControl(control, point); }
	Ptr<INativeDelay> OpenDelay() const { return tooltipOpenDelay; }
	Ptr<INativeDelay> CloseDelay() const { return tooltipCloseDelay; }
	static vint CloseDelayMs() { return TooltipDelayCloseTime; }
};

GuiButton *AddTooltip(ExtraTooltipHost& host) {
	host.SetClientSize(Size(320, 180));
	auto *button = new GuiButton(theme::ThemeName::Button);
	button->GetBoundsComposition()->SetExpectedBounds(Rect(Point(12, 12), Size(180, 32)));
	auto *content = new GuiLabel(theme::ThemeName::Label);
	content->SetText(L"sample");
	button->SetTooltipControl(content);
	host.AddChild(button);
	host.ShowDeactivated();
	host.ForceCalculateSizeImmediately();
	return button;
}

GuiTooltip *ShownTooltip(GuiControl *owner) {
	for (auto *candidate : GetApplication()->GetWindows()) {
		auto *tooltip = dynamic_cast<GuiTooltip *>(candidate);
		if (tooltip != nullptr && tooltip->GetTemporaryContentControl() == owner->GetTooltipControl()) {
			if (tooltip->GetNativeWindow() == nullptr || !tooltip->GetOpening()) throw std::runtime_error("Tooltip has no open native host");
			return tooltip;
		}
	}
	throw std::runtime_error("Shared tooltip missing");
}

void OpenTooltip(ExtraTooltipHost& host, GuiButton *button) {
	auto bounds = button->GetBoundsComposition()->GetGlobalBounds();
	host.Move(button, Point((bounds.x1 + bounds.x2) / 2, (bounds.y1 + bounds.y2) / 2));
	auto pending = host.OpenDelay();
	if (!pending || !pending->Delay(0)) throw std::runtime_error("Tooltip open delay unavailable");
	ReproAsync().ExecuteAsyncTasks();
	if (pending->GetStatus() != INativeDelay::Executed || GetApplication()->GetTooltipOwner() != button) throw std::runtime_error("Tooltip open did not complete");
	ShownTooltip(button);
}

// The mouse-leave close is queued through DelayExecuteInMainThread without
// retaining its handle, so the host cannot cancel it before the owner it
// captured disappears. Execute that real callback after the owner is gone.
int TooltipCloseAfterOwnerDrop() {
	auto host = std::make_unique<ExtraTooltipHost>();
	auto *button = AddTooltip(*host);
	OpenTooltip(*host, button);
	host->Move(nullptr, Point(-1, -1));
	host->GetContainerComposition()->RemoveChild(button->GetBoundsComposition());
	delete button;
	std::printf("owner_destroyed=1 queued_mouse_leave_close_due=1\n");
	std::fflush(stdout);
	Sleep(static_cast<DWORD>(ExtraTooltipHost::CloseDelayMs()) + 50);
	ReproAsync().ExecuteAsyncTasks();
	std::printf("queued_close_callback_returned=1\n");
	return 0;
}

int TooltipLifetime(bool executeDeletedChild) {
	auto host = std::make_unique<ExtraTooltipHost>();
	auto *button = AddTooltip(*host);
	OpenTooltip(*host, button);
	auto closer = host->CloseDelay();
	if (!closer || closer->GetStatus() != INativeDelay::Pending) throw std::runtime_error("Lifetime close was not pending");
	if (executeDeletedChild) {
		host->GetContainerComposition()->RemoveChild(button->GetBoundsComposition());
		delete button;
		if (!closer->Delay(0)) throw std::runtime_error("Cannot make real lifetime close due");
		std::printf("tooltip_child_destroyed=1; executing retained lifetime callback\n");
		std::fflush(stdout);
		ReproAsync().ExecuteAsyncTasks();
		std::printf("lifetime_callback_returned=1\n");
		return 0;
	}
	host.reset();
	bool canceled = closer->GetStatus() == INativeDelay::Canceled;
	std::printf("host_destroyed=1 lifetime_status=%d expected_canceled=%d\n",
				static_cast<int>(closer->GetStatus()), static_cast<int>(INativeDelay::Canceled));
	std::fflush(stdout);
	return canceled ? 0 : 2;
}

class InspectTooltip final : public GuiTooltip {
	public:
	InspectTooltip() : GuiTooltip(theme::ThemeName::Tooltip) {}
	void Tick() { GlobalTimer(); }
	vint PositionType() const { return popupType; }
	bool HasPositionOwner() const { return popupType == 3 && popupInfo._3.control != nullptr; }
};

int TooltipDetach(bool executeAfterOwnerDeletion) {
	auto host = std::make_unique<ExtraTooltipHost>();
	auto *button = AddTooltip(*host);
	auto content = std::make_unique<GuiLabel>(theme::ThemeName::Label);
	content->SetText(L"sample");
	InspectTooltip tooltip;
	tooltip.SetTemporaryContentControl(content.get());
	tooltip.ShowPopup(button, Point(10, 10));
	tooltip.ForceCalculateSizeImmediately();
	tooltip.SetTemporaryContentControl(nullptr);
	bool revoked = tooltip.PositionType() == -1 && !tooltip.HasPositionOwner();
	std::printf("content_detached=%d popup_position_type=%lld position_owner_retained=%d expected_revoked=1\n",
				static_cast<int>(tooltip.GetTemporaryContentControl() == nullptr), static_cast<long long>(tooltip.PositionType()), static_cast<int>(tooltip.HasPositionOwner()));
	std::fflush(stdout);
	if (executeAfterOwnerDeletion) {
		host.reset();
		std::printf("origin_owner_destroyed=1; invoking real tooltip timer\n");
		std::fflush(stdout);
		tooltip.Tick();
		std::printf("tooltip_timer_returned=1\n");
	}
	return revoked ? 0 : 2;
}

int TooltipRefit() {
	ExtraTooltipHost host;
	auto *button = AddTooltip(host);
	auto content = std::make_unique<GuiLabel>(theme::ThemeName::Label);
	content->SetText(L"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW");
	InspectTooltip tooltip;
	tooltip.SetPreferredContentWidth(20);
	tooltip.SetTemporaryContentControl(content.get());
	tooltip.SetClientSize(Size(10, 10));
	tooltip.ShowPopup(button, Point(10, 10));
	tooltip.ForceCalculateSizeImmediately();
	tooltip.Tick();
	auto before = tooltip.GetClientSize();
	content->SetText(L"i");
	tooltip.ForceCalculateSizeImmediately();
	tooltip.Tick();
	tooltip.ForceCalculateSizeImmediately();
	auto after = tooltip.GetClientSize();
	auto minimum = tooltip.GetBoundsComposition()->GetCachedMinSize();
	std::printf("long_client=%lld,%lld short_client=%lld,%lld short_minimum=%lld,%lld\n",
				static_cast<long long>(before.x), static_cast<long long>(before.y), static_cast<long long>(after.x), static_cast<long long>(after.y),
				static_cast<long long>(minimum.x), static_cast<long long>(minimum.y));
	tooltip.SetTemporaryContentControl(nullptr);
	if (before.x <= minimum.x) throw std::runtime_error("Long-to-short content minimum did not change");
	return after.x < before.x && after.x >= minimum.x && after.y >= minimum.y ? 0 : 2;
}

int TooltipReuse() {
	std::optional<ExtraTooltipHost> host;
	host.emplace();
	auto *first = AddTooltip(*host);
	if (!first->DisplayTooltip(Point(10, 10))) throw std::runtime_error("First tooltip failed to open");
	auto *cached = ShownTooltip(first);
	auto previous = cached->GetDisposedFlag();
	auto address = &*host;
	cached->SetTemporaryContentControl(nullptr);
	GetCurrentController()->WindowService()->DestroyNativeWindow(cached->GetNativeWindow());
	if (cached->GetNativeWindow() != nullptr) throw std::runtime_error("Native popup did not retire");
	host.reset();
	host.emplace();
	if (&*host != address) throw std::runtime_error("Host storage was not reused");
	auto *second = AddTooltip(*host);
	std::printf("same_host_address=1 cached_tooltip_alive=%d cached_native_missing=%d; displaying replacement\n",
				static_cast<int>(!previous->IsDisposed()), static_cast<int>(cached->GetNativeWindow() == nullptr));
	std::fflush(stdout);
	bool accepted = second->DisplayTooltip(Point(10, 10));
	bool retiredOld = previous->IsDisposed();
	bool live = false;
	for (auto *candidate : GetApplication()->GetWindows()) {
		auto *tooltip = dynamic_cast<GuiTooltip *>(candidate);
		if (tooltip != nullptr && tooltip->GetTemporaryContentControl() == second->GetTooltipControl()) {
			live = tooltip->GetNativeWindow() != nullptr && tooltip->GetOpening();
		}
	}
	std::printf("display_accepted=%d old_cache_retired=%d replacement_native_live=%d\n", static_cast<int>(accepted), static_cast<int>(retiredOld), static_cast<int>(live));
	return accepted && retiredOld && live ? 0 : 2;
}

bool IsExtraRepro(std::wstring_view value) {
	return value == L"picker-absolute" || value == L"picker-lifetime" || value == L"tooltip-close-uaf" ||
		   value == L"tooltip-lifetime" || value == L"tooltip-child-uaf" || value == L"tooltip-detach" ||
		   value == L"tooltip-owner-uaf" || value == L"tooltip-refit" || value == L"tooltip-reuse";
}
int RunExtraRepro(std::wstring_view value) {
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	if (value == L"picker-absolute") return PickerAbsolute();
	if (value == L"picker-lifetime") return PickerLifetime();
	if (value == L"tooltip-close-uaf") return TooltipCloseAfterOwnerDrop();
	if (value == L"tooltip-lifetime") return TooltipLifetime(false);
	if (value == L"tooltip-child-uaf") return TooltipLifetime(true);
	if (value == L"tooltip-detach") return TooltipDetach(false);
	if (value == L"tooltip-owner-uaf") return TooltipDetach(true);
	if (value == L"tooltip-refit") return TooltipRefit();
	if (value == L"tooltip-reuse") return TooltipReuse();
	throw std::runtime_error("Unknown extra reproduction");
}
