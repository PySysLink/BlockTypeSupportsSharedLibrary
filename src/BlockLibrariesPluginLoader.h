#ifndef SRC_BLOCK_LIBRARIES_PLUGING_LOADER
#define SRC_BLOCK_LIBRARIES_PLUGING_LOADER

#include <map>
#include <memory>
#include <string>
#include <dlfcn.h> // For Linux/macOS dynamic linking. Use `windows.h` for Windows.
#include <PySysLinkBase/Logging.h>
#include <filesystem>
#include <type_traits>
#include <stdexcept>
#include <complex>
#include <iostream>

#include "ISharedLibraryBlockFactory.h"

namespace BlockTypeSupports::SharedLibrarySupport {

    class BlockLibrariesPluginLoader {
        public:
            std::map<std::string, std::unique_ptr<ISharedLibraryBlockFactory>> LoadPlugins(const std::string& pluginDirectory) 
            {                
                std::map<std::string, std::unique_ptr<ISharedLibraryBlockFactory>> factoryRegistry;
                
                for (const auto& pluginPath : this->FindSharedLibraries(pluginDirectory)) {
                    PSL_LOG_DEBUG("plugin/shared-library", "Trying to load plugin: {}", pluginPath);

                    void* handle = dlopen(pluginPath.c_str(), RTLD_LAZY);
                    if (!handle) {
                        PSL_LOG_WARN("plugin/shared-library", "The block library {} could not be loaded, its blocks are not available: {}", pluginPath, dlerror());
                        continue;
                    }
                    PSL_LOG_DEBUG("plugin/shared-library", "Handle obtained for plugin: {}", pluginPath);

                    auto registerFunc = reinterpret_cast<void(*)(std::map<std::string, std::unique_ptr<ISharedLibraryBlockFactory>>&)>(dlsym(handle, "RegisterSharedLibraryFactories"));
                    PSL_LOG_DEBUG("plugin/shared-library", "registerFunc get from plugin: {}", pluginPath);

                    if (!registerFunc) {
                        PSL_LOG_WARN("plugin/shared-library", "The block library {} does not have its entry point, its blocks are not available", pluginPath);
                        dlclose(handle);
                        continue;
                    }

                    PSL_LOG_DEBUG("plugin/shared-library", "Block library plugin loaded: {}", pluginPath);
                    registerFunc(factoryRegistry);
                }
                return factoryRegistry;
            }

        private:
            std::vector<std::string> FindSharedLibraries(const std::string& searchDirectory) {
                std::vector<std::string> sharedLibraries;

                try {
                    // Recursively iterate over the contents of the search directory
                    for (const auto& entry : std::filesystem::recursive_directory_iterator(searchDirectory)) {
                        if (entry.is_regular_file()) {
                            const std::string filename = entry.path().filename().string();
                            if (filename.find("libBlockLibraries") == 0 && this->StringEndsWith(filename, ".so") && this->StringContains(filename, "SharedLibrary")) {
                                sharedLibraries.push_back(entry.path().string());
                            }
                        }
                    }
                } catch (const std::filesystem::filesystem_error& e) {
                    PSL_LOG_WARN("plugin/shared-library", "Error accessing directory: {}", e.what());
                }

                return sharedLibraries;
            }

            bool StringEndsWith(const std::string& str, const std::string& suffix) {
                return str.size() >= suffix.size() &&
                    str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
            }

            bool StringContains(const std::string& str, const std::string& substring) {
                return str.find(substring) != std::string::npos;
            }
    };

} // namespace BlockTypeSupports::SharedLibrarySupport

#endif /* SRC_BLOCK_LIBRARIES_PLUGING_LOADER */
