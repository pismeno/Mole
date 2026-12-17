#pragma once

namespace mole {

struct ResourcesContext;
class MaterialShaderLayoutReflector;
class MaterialShaderLayoutRegistry;
class BindlessTextureRegistry;
class MaterialPacker;
class PackedMaterialCache;
class IRenderer;

struct RenderingContext {
  ResourcesContext* resources_context;

  MaterialShaderLayoutReflector* material_shader_layout_reflector;
  MaterialShaderLayoutRegistry* material_shader_layout_registry;
  BindlessTextureRegistry* bindless_texture_registry;
  MaterialPacker* material_packer;
  PackedMaterialCache* packed_material_cache;
  IRenderer* renderer;
};

} // mole
