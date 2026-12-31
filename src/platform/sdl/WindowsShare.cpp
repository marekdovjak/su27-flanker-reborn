// The system's window for sharing a file on Windows (.claude/docs/platform.md "Sharing a file"): the same one the
// Explorer's "Share" opens, for a program without a package through IDataTransferManagerInterop.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define WINRT_NO_SOURCE_LOCATION // else this file's whole path is in the program
#include <windows.h>

#include <roapi.h>
#include <shobjidl_core.h>

#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>

#include <filesystem>
#include <string>

namespace reborn::platform
{

namespace
{
using winrt::Windows::ApplicationModel::DataTransfer::DataRequest;
using winrt::Windows::ApplicationModel::DataTransfer::DataRequestedEventArgs;
using winrt::Windows::ApplicationModel::DataTransfer::DataTransferManager;
using winrt::Windows::Storage::IStorageItem;
using winrt::Windows::Storage::StorageFile;

// The window's manager and who answers it. Never destroyed: COM may be gone when the program's statics go.
struct Sharing
{
    DataTransferManager manager{nullptr};
    winrt::event_token asked{};
};

Sharing& sharing()
{
    static Sharing* const only = new Sharing;

    return *only;
}

std::string words(const winrt::hresult_error& error)
{
    return winrt::to_string(error.message());
}

// The system asks what is shared once its window opens; the file is found meanwhile.
winrt::fire_and_forget give(DataRequestedEventArgs args, std::wstring path, std::wstring title)
{
    const DataRequest request = args.Request();
    const auto later = request.GetDeferral();

    try
    {
        request.Data().Properties().Title(title);

        const StorageFile file = co_await StorageFile::GetFileFromPathAsync(path);

        request.Data().SetStorageItems(winrt::single_threaded_vector<IStorageItem>({file}), true);
    }
    catch (const winrt::hresult_error& error)
    {
        request.FailWithDisplayText(error.message());
    }

    later.Complete();
}
} // namespace

// The window over `hwnd` with the file; false with the reason in `error`.
bool shareWindowsFile(void* hwnd, const char* path, const char* title, std::string& error)
{
    try
    {
        // SDL has the thread's apartment already; another kind of it serves as well.
        const HRESULT apartment = RoInitialize(RO_INIT_SINGLETHREADED);

        if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE)
        {
            winrt::throw_hresult(apartment);
        }

        const HWND window = static_cast<HWND>(hwnd);
        const std::wstring whole =
            std::filesystem::absolute(winrt::to_hstring(path).c_str()).make_preferred().wstring();
        const std::wstring named = winrt::to_hstring(title).c_str();
        const auto interop = winrt::get_activation_factory<DataTransferManager, IDataTransferManagerInterop>();
        Sharing& now = sharing();

        if (now.manager != nullptr)
        {
            now.manager.DataRequested(now.asked); // the file before is no longer given
            now.manager = nullptr;
        }

        DataTransferManager manager{nullptr};

        winrt::check_hresult(
            interop->GetForWindow(window, winrt::guid_of<DataTransferManager>(), winrt::put_abi(manager)));
        now.asked = manager.DataRequested([whole, named](const DataTransferManager&, const DataRequestedEventArgs& args)
                                          { give(args, whole, named); });
        now.manager = manager;
        winrt::check_hresult(interop->ShowShareUIForWindow(window));

        return true;
    }
    catch (const winrt::hresult_error& failed)
    {
        error = words(failed);
    }
    catch (const std::exception& failed)
    {
        error = failed.what();
    }

    return false;
}

} // namespace reborn::platform

#endif
