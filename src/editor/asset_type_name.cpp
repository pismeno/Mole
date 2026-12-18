#include "editor/asset_type_name.hpp"

#include <string>

#include "resources/asset_types.hpp"

namespace mole {

std::string asset_type_name(EAssetType type) {
  switch (type) {
    case EAssetType::Text: return "Text";
    case EAssetType::GenericBinary: return "Binary";
    case EAssetType::VertexShader: return "Vertex Shader";
    case EAssetType::FragmentShader: return "Fragment Shader";
    case EAssetType::ComputeShader: return "Compute Shader";
    case EAssetType::GeometryShader: return "Geometry Shader";
    case EAssetType::TessControlShader: return "Tess Control Shader";
    case EAssetType::TessEvaluationShader: return "Tess Evaluation Shader";
    case EAssetType::Image: return "Image";
    case EAssetType::Scene: return "Scene";
    case EAssetType::Material: return "Material";
    case EAssetType::Unkown: break;
  }
  return "Unknown type";
}

} // mole
