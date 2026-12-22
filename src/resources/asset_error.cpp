#include "star/resources/asset_error.hpp"

namespace star::resources {
    std::string_view describe(const AssetError error) {
        switch (error) {
            case AssetError::NotFound:
                return "the asset does not exist or cannot be opened";
            case AssetError::Malformed:
                return "the file is damaged or is not what its name says";
            case AssetError::Unsupported:
                return "the file uses something the engine does not support";
            case AssetError::UploadFailed:
                return "the graphics device refused it";
            case AssetError::WriteFailed:
                return "the file could not be written";
        }
        return "unknown error";
    }
} // namespace star::resources
