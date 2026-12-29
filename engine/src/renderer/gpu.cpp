#include "gpu.hpp"

namespace spaghetti::gpu {
  bool gpu_init(GPU* g, const char* title, int w, int h, bool hidden) {
    *g = {};
    if (!SDL_Init(SDL_INIT_VIDEO)) {
      SDL_Log("SDL_Init failed: %s", SDL_GetError());
      return false;
    }

    g->window = SDL_CreateWindow(title, w, h, SDL_WINDOW_RESIZABLE | (hidden ? SDL_WINDOW_HIDDEN : 0));
    if (!g->window) {
      SDL_Log("Window failed: %s", SDL_GetError());
      gpu_shutdown(g);
      return false;
    }

    // Validation layers only when asked for: players rarely have them installed.
    g->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, SDL_getenv("SPAGHETTI_GPU_DEBUG") != nullptr, nullptr);
    if (!g->device) {
      SDL_Log("Device failed: %s", SDL_GetError());
      gpu_shutdown(g);
      return false;
    }
    SDL_Log("Backend: %s", SDL_GetGPUDeviceDriver(g->device));

    g->claimed = SDL_ClaimWindowForGPUDevice(g->device, g->window);
    if (!g->claimed) {
      SDL_Log("Claim failed: %s", SDL_GetError());
      gpu_shutdown(g);
      return false;
    }

    return true;
  }

  void gpu_shutdown(GPU* g) {
    if (g->device) SDL_WaitForGPUIdle(g->device);
    if (g->claimed) SDL_ReleaseWindowFromGPUDevice(g->device, g->window);
    if (g->device) SDL_DestroyGPUDevice(g->device);
    if (g->window) SDL_DestroyWindow(g->window);
    *g = {};
  }

  bool depth_ensure(DepthTarget *d, GPU* g, uint32_t w, uint32_t h, bool sampled, SDL_GPUSampleCount samples) {
    if (d->tex && d->w == w && d->h == h && d->samples == samples) return true;

    if (d->tex) SDL_ReleaseGPUTexture(g->device, d->tex);

    SDL_GPUTextureCreateInfo ti{};
    ti.type                 = SDL_GPU_TEXTURETYPE_2D;
    ti.format               = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    ti.usage                = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET
                            | (sampled ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0);
    ti.width                = w;
    ti.height               = h;
    ti.layer_count_or_depth = 1;
    ti.num_levels           = 1;
    ti.sample_count         = samples;

    d->tex = SDL_CreateGPUTexture(g->device, &ti);
    d->w   = w;
    d->h   = h;
    d->samples = samples;
    if (!d->tex) SDL_Log("Depth texture failed: %s", SDL_GetError());
    return d->tex != nullptr;
  }

  void depth_destroy(DepthTarget *d, GPU* g) {
    if (d->tex) SDL_ReleaseGPUTexture(g->device, d->tex);
    *d = {};
  }

  bool color_ensure(ColorTarget* c, GPU* g, uint32_t w, uint32_t h, SDL_GPUSampleCount samples, bool sampled) {
    if (c->tex && c->w == w && c->h == h && c->samples == samples) return true;
    color_destroy(c, g);

    SDL_GPUTextureCreateInfo ti{};
    ti.type                 = SDL_GPU_TEXTURETYPE_2D;
    ti.format               = SDL_GetGPUSwapchainTextureFormat(g->device, g->window);
    ti.usage                = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (sampled ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0);
    ti.width                = w;
    ti.height               = h;
    ti.layer_count_or_depth = 1;
    ti.num_levels           = 1;
    ti.sample_count         = samples;
    c->tex = SDL_CreateGPUTexture(g->device, &ti);
    c->w = w;
    c->h = h;
    c->samples = samples;
    if (!c->tex) SDL_Log("Colour target failed: %s", SDL_GetError());
    return c->tex != nullptr;
  }

  void color_destroy(ColorTarget* c, GPU* g) {
    if (c->tex) SDL_ReleaseGPUTexture(g->device, c->tex);
    *c = {};
  }

  int supported_samples(const GPU* g, int wanted) {
    const SDL_GPUTextureFormat color = SDL_GetGPUSwapchainTextureFormat(g->device, g->window);
    for (int k = 3; k > 0; k--) {
      const auto count = SDL_GPUSampleCount(k);      // SDL counts them 0, 1, 2, 3 for 1, 2, 4, 8
      if ((1 << k) <= wanted && SDL_GPUTextureSupportsSampleCount(g->device, color, count)
          && SDL_GPUTextureSupportsSampleCount(g->device, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, count)) return 1 << k;
    }
    return 1;
  }

  Frame frame_begin(const GPU* g) {
    Frame f{};
    f.cmd = SDL_AcquireGPUCommandBuffer(g->device);
    SDL_WaitAndAcquireGPUSwapchainTexture(f.cmd, g->window, &f.color, &f.w, &f.h);
    return f;
  }

  void frame_end(Frame* f) {
    SDL_SubmitGPUCommandBuffer(f->cmd);   // always submit, even with color == NULL
    *f = {};
  }

  SDL_GPURenderPass *begin_depth_pass(SDL_GPUCommandBuffer* cmd, const DepthTarget* d) {
    SDL_GPUDepthStencilTargetInfo ds{};
    ds.texture          = d->tex;
    ds.clear_depth      = 1.0f;
    ds.load_op          = SDL_GPU_LOADOP_CLEAR;
    ds.store_op         = SDL_GPU_STOREOP_STORE;
    ds.stencil_load_op  = SDL_GPU_LOADOP_DONT_CARE;
    ds.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    return SDL_BeginGPURenderPass(cmd, nullptr, 0, &ds);
  }

  bool dynbuf_reserve(DynamicBuffer* b, GPU* g, SDL_GPUBufferUsageFlags usage, uint32_t bytes) {
    if (b->buf && b->capacity >= bytes) return true;
    uint32_t cap = b->capacity ? b->capacity : 4096;
    while (cap < bytes) cap *= 2;
    dynbuf_destroy(b, g);

    SDL_GPUBufferCreateInfo bi{};
    bi.usage = usage;
    bi.size  = cap;
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size  = cap;
    b->buf = SDL_CreateGPUBuffer(g->device, &bi);
    b->transfer = SDL_CreateGPUTransferBuffer(g->device, &ti);
    if (!b->buf || !b->transfer) {
      SDL_Log("Dynamic buffer failed: %s", SDL_GetError());
      dynbuf_destroy(b, g);
      return false;
    }
    b->capacity = cap;
    return true;
  }

  void* dynbuf_map(DynamicBuffer* b, GPU* g) {
    return SDL_MapGPUTransferBuffer(g->device, b->transfer, true);
  }

  void dynbuf_upload(DynamicBuffer* b, GPU* g, SDL_GPUCommandBuffer* cmd, uint32_t bytes) {
    SDL_UnmapGPUTransferBuffer(g->device, b->transfer);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src{ b->transfer, 0 };
    SDL_GPUBufferRegion dst{ b->buf, 0, bytes };
    SDL_UploadToGPUBuffer(copy, &src, &dst, true);
    SDL_EndGPUCopyPass(copy);
  }

  void dynbuf_destroy(DynamicBuffer* b, GPU* g) {
    if (b->buf) SDL_ReleaseGPUBuffer(g->device, b->buf);
    if (b->transfer) SDL_ReleaseGPUTransferBuffer(g->device, b->transfer);
    *b = {};
  }

  SDL_GPURenderPass *begin_main_pass(const Frame* f, const ColorTarget* msaa, const DepthTarget* d, SDL_FColor clear) {
    SDL_GPUColorTargetInfo color{};
    color.texture     = f->color;
    color.clear_color = clear;
    color.load_op     = SDL_GPU_LOADOP_CLEAR;
    color.store_op    = SDL_GPU_STOREOP_STORE;
    if (msaa) {
      color.texture         = msaa->tex;
      color.resolve_texture = f->color;
      color.store_op        = SDL_GPU_STOREOP_RESOLVE;
      color.cycle           = true;
    }

    SDL_GPUDepthStencilTargetInfo ds{};
    ds.texture          = d->tex;
    ds.clear_depth      = 1.0f;
    ds.load_op          = SDL_GPU_LOADOP_CLEAR;
    ds.store_op         = SDL_GPU_STOREOP_DONT_CARE;
    ds.stencil_load_op  = SDL_GPU_LOADOP_DONT_CARE;
    ds.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    return SDL_BeginGPURenderPass(f->cmd, &color, 1, &ds);
  }

  SDL_GPURenderPass *begin_overlay_pass(const Frame* f) {
    SDL_GPUColorTargetInfo color{};
    color.texture  = f->color;
    color.load_op  = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    return SDL_BeginGPURenderPass(f->cmd, &color, 1, nullptr);
  }

  SDL_GPUShader* load_shader(gpu::GPU* g, const char* name, SDL_GPUShaderStage stage, uint32_t num_uniform_buffers, uint32_t num_samplers, uint32_t num_storage_buffers) {
    // Compiled SPIR-V lives where the build put it (SPAGHETTI_SHADER_DIR); fall back to ./shaders/compiled.
    const char* base = SDL_GetBasePath();
    char beside[1024];
    SDL_snprintf(beside, sizeof(beside), "%sshaders/compiled", base ? base : "");
    const char* dirs[] = {
      beside,
#ifdef SPAGHETTI_SHADER_DIR
      SPAGHETTI_SHADER_DIR,
#endif
      "shaders/compiled",
    };
    size_t size = 0;
    void* code = nullptr;
    char path[1200];
    for (const char* dir : dirs) {
      SDL_snprintf(path, sizeof(path), "%s/%s", dir, name);
      code = SDL_LoadFile(path, &size);
      if (code) break;
    }
    if (!code) {
      SDL_Log("could not find compiled shader %s (is the shader build step enabled?)", name);
      return nullptr;
    }

    SDL_GPUShaderCreateInfo info {};
    info.code                   = static_cast<const uint8_t*>(code);
    info.code_size              = size;
    info.entrypoint             = "main";
    info.format                 = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage                  = stage;
    info.num_uniform_buffers    = num_uniform_buffers;
    info.num_samplers           = num_samplers;
    info.num_storage_buffers    = num_storage_buffers;

    SDL_GPUShader* shader = SDL_CreateGPUShader(g->device, &info);
    SDL_free(code);
    if (!shader) SDL_Log("Shader %s failed: %s", name, SDL_GetError());
    return shader;
  }

}