#include <climits>
#include <memory>

#include <SDL3/SDL_system.h>
#include <android/asset_manager_jni.h>
#include <jni.h>
#include <unistd.h>

#include "star/platform/system.hpp"

namespace star::platform {
    static AAssetManager* assets() {
        static AAssetManager* const manager = [] {
            auto* java = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
            const auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
            const auto type = java->GetObjectClass(activity);
            const auto get = java->GetMethodID(type, "getAssets", "()Landroid/content/res/AssetManager;");
            const auto found = java->NewGlobalRef(java->CallObjectMethod(activity, get));
            java->DeleteLocalRef(type);
            java->DeleteLocalRef(activity);
            return AAssetManager_fromJava(java, found);
        }();
        return manager;
    }

    FilePart shipped_file(const std::filesystem::path& path) {
        const std::unique_ptr<AAsset, decltype(&AAsset_close)> asset{
            AAssetManager_open(assets(), path.c_str(), AASSET_MODE_RANDOM), &AAsset_close};
        off64_t offset = 0;
        off64_t size = 0;
        const int file = asset ? AAsset_openFileDescriptor64(asset.get(), &offset, &size) : -1;
        if (file < 0)
            return path;
        std::error_code ec;
        const auto package = std::filesystem::read_symlink("/proc/self/fd/" + std::to_string(file), ec);
        close(file);
        return {package, static_cast<u64>(offset), static_cast<u64>(size)};
    }

    std::vector<ShippedFile> shipped_files(const std::filesystem::path& folder) {
        std::vector<ShippedFile> files;
        const std::unique_ptr<AAssetDir, decltype(&AAssetDir_close)> listed{
            AAssetManager_openDir(assets(), folder.c_str()), &AAssetDir_close};
        while (const char* name = AAssetDir_getNextFileName(listed.get()))
            files.push_back({name, shipped_file(folder / name)});
        return files;
    }
} // namespace star::platform
