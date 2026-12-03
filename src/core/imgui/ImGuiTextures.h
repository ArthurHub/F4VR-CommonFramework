#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include <d3d11.h>
#include <wrl/client.h>

#include "core/render/Texture.h"

struct ImTextureData;

namespace f4cf::imgui::internal
{
    /**
     * A part of one of ImGui's own textures to write on the render thread, before the frame that follows
     * it is drawn: the pixels of the box, in rows from its top, 4 bytes a pixel.
     */
    struct TextureWrite
    {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        D3D11_BOX box{};
        std::vector<std::uint8_t> pixels;
    };

    /**
     * ImGui's own textures, its font atlas, on the GPU: made and answered on the game thread, their new parts written
     * on the render thread.
     */
    class Textures
    {
    public:
        static Textures& get();

        std::vector<TextureWrite> update(ID3D11Device* device);
        void addViews(std::vector<render::TextureView>& views) const;
        static void write(ID3D11DeviceContext* context, std::span<const TextureWrite> writes);

    private:
        /**
         * The GPU texture made for one of ImGui's textures, and its view, which is ImGui's id for it.
         */
        struct GpuTexture
        {
            Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
            render::TextureView view;
        };

        Textures() = default;

        void create(ID3D11Device* device, ImTextureData* tex);

        // game thread only: the GPU textures, by the UniqueID of ImGui's texture
        std::unordered_map<int, GpuTexture> _textures;
    };
}
