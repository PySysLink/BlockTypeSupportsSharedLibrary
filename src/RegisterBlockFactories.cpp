#include <PySysLinkBase/IBlockFactory.h>
#include "BlockFactorySharedLibrary.h"
#include <PySysLinkBase/Logging.h>

extern "C" void RegisterBlockFactories(std::map<std::string, std::shared_ptr<PySysLinkBase::IBlockFactory>>& registry, std::map<std::string, PySysLinkBase::ConfigurationValue> pluginConfiguration) {
    registry["SharedLibrary"] = std::make_shared<BlockTypeSupports::SharedLibrarySupport::BlockFactorySharedLibrary>(pluginConfiguration);
}

PSL_DEFINE_PLUGIN_LOGGER("plugin/shared-library");
