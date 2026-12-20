/* Generated LWJGL SDL3 stub entry points. Do not edit by hand. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include <string.h>

SDL_Surface * SDL_AcquireCameraFrame(SDL_Camera *camera, Uint64 *timestampNS) { return 0; }
SDL_GPUCommandBuffer * SDL_AcquireGPUCommandBuffer(SDL_GPUDevice *device) { return 0; }
bool SDL_AcquireGPUSwapchainTexture(SDL_GPUCommandBuffer *command_buffer, SDL_Window *window, SDL_GPUTexture **swapchain_texture, Uint32 *swapchain_texture_width, Uint32 *swapchain_texture_height) { return 0; }
bool SDL_AddEventWatch(SDL_EventFilter filter, void *userdata) { return 0; }
int SDL_AddGamepadMapping(const char *mapping) { return 0; }
int SDL_AddGamepadMappingsFromFile(const char *file) { return 0; }
int SDL_AddGamepadMappingsFromIO(SDL_IOStream *src, bool closeio) { return 0; }
bool SDL_AddHintCallback(const char *name, SDL_HintCallback callback, void *userdata) { return 0; }
SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void *userdata) { return 0; }
SDL_TimerID SDL_AddTimerNS(Uint64 interval, SDL_NSTimerCallback callback, void *userdata) { return 0; }
bool SDL_AddVulkanRenderSemaphores(SDL_Renderer *renderer, Uint32 wait_stage_mask, Sint64 wait_semaphore, Sint64 signal_semaphore) { return 0; }
SDL_AsyncIO * SDL_AsyncIOFromFile(const char *file, const char *mode) { return 0; }
SDL_JoystickID SDL_AttachVirtualJoystick(const SDL_VirtualJoystickDesc *desc) { return 0; }
bool SDL_AudioDevicePaused(SDL_AudioDeviceID devid) { return 0; }
bool SDL_AudioStreamDevicePaused(SDL_AudioStream *stream) { return 0; }
SDL_GPUComputePass * SDL_BeginGPUComputePass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUStorageTextureReadWriteBinding *storage_texture_bindings, Uint32 num_storage_texture_bindings, const SDL_GPUStorageBufferReadWriteBinding *storage_buffer_bindings, Uint32 num_storage_buffer_bindings) { return 0; }
SDL_GPUCopyPass * SDL_BeginGPUCopyPass(SDL_GPUCommandBuffer *command_buffer) { return 0; }
SDL_GPURenderPass * SDL_BeginGPURenderPass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUColorTargetInfo *color_target_infos, Uint32 num_color_targets, const SDL_GPUDepthStencilTargetInfo *depth_stencil_target_info) { return 0; }
bool SDL_BindAudioStream(SDL_AudioDeviceID devid, SDL_AudioStream *stream) { return 0; }
bool SDL_BindAudioStreams(SDL_AudioDeviceID devid, SDL_AudioStream * const *streams, int num_streams) { return 0; }
void SDL_BindGPUComputePipeline(SDL_GPUComputePass *compute_pass, SDL_GPUComputePipeline *compute_pipeline) { (void)0; }
void SDL_BindGPUComputeSamplers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUComputeStorageBuffers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUComputeStorageTextures(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUTexture *const *storage_textures, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUFragmentSamplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUFragmentStorageBuffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUFragmentStorageTextures(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUTexture *const *storage_textures, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUGraphicsPipeline(SDL_GPURenderPass *render_pass, SDL_GPUGraphicsPipeline *graphics_pipeline) { (void)0; }
void SDL_BindGPUIndexBuffer(SDL_GPURenderPass *render_pass, const SDL_GPUBufferBinding *binding, SDL_GPUIndexElementSize index_element_size) { (void)0; }
void SDL_BindGPUVertexBuffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUBufferBinding *bindings, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUVertexSamplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUVertexStorageBuffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings) { (void)0; }
void SDL_BindGPUVertexStorageTextures(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUTexture *const *storage_textures, Uint32 num_bindings) { (void)0; }
void SDL_BlitGPUTexture(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUBlitInfo *info) { (void)0; }
bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect) { return 0; }
bool SDL_BlitSurface9Grid(SDL_Surface *src, const SDL_Rect *srcrect, int left_width, int right_width, int top_height, int bottom_height, float scale, SDL_ScaleMode scaleMode, SDL_Surface *dst, const SDL_Rect *dstrect) { return 0; }
bool SDL_BlitSurfaceScaled(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect, SDL_ScaleMode scaleMode) { return 0; }
bool SDL_BlitSurfaceTiled(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect) { return 0; }
bool SDL_BlitSurfaceTiledWithScale(SDL_Surface *src, const SDL_Rect *srcrect, float scale, SDL_ScaleMode scaleMode, SDL_Surface *dst, const SDL_Rect *dstrect) { return 0; }
bool SDL_BlitSurfaceUnchecked(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect) { return 0; }
bool SDL_BlitSurfaceUncheckedScaled(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect, SDL_ScaleMode scaleMode) { return 0; }
Uint32 SDL_CalculateGPUTextureFormatSize(SDL_GPUTextureFormat format, Uint32 width, Uint32 height, Uint32 depth_or_layer_count) { return 0; }
bool SDL_CancelGPUCommandBuffer(SDL_GPUCommandBuffer *command_buffer) { return 0; }
bool SDL_CaptureMouse(bool enabled) { return 0; }
bool SDL_ClaimWindowForGPUDevice(SDL_GPUDevice *device, SDL_Window *window) { return 0; }
void SDL_CleanupTLS(void) { (void)0; }
bool SDL_ClearAudioStream(SDL_AudioStream *stream) { return 0; }
bool SDL_ClearClipboardData(void) { return 0; }
bool SDL_ClearError(void) { return 0; }
bool SDL_ClearProperty(SDL_PropertiesID props, const char *name) { return 0; }
bool SDL_ClearSurface(SDL_Surface *surface, float r, float g, float b, float a) { return 0; }
void SDL_ClickTrayEntry(SDL_TrayEntry *entry) { (void)0; }
bool SDL_CloseAsyncIO(SDL_AsyncIO *asyncio, bool flush, SDL_AsyncIOQueue *queue, void *userdata) { return 0; }
void SDL_CloseAudioDevice(SDL_AudioDeviceID devid) { (void)0; }
void SDL_CloseCamera(SDL_Camera *camera) { (void)0; }
void SDL_CloseGamepad(SDL_Gamepad *gamepad) { (void)0; }
void SDL_CloseHaptic(SDL_Haptic *haptic) { (void)0; }
bool SDL_CloseIO(SDL_IOStream *context) { return 0; }
void SDL_CloseJoystick(SDL_Joystick *joystick) { (void)0; }
void SDL_CloseSensor(SDL_Sensor *sensor) { (void)0; }
bool SDL_CloseStorage(SDL_Storage *storage) { return 0; }
SDL_BlendMode SDL_ComposeCustomBlendMode(SDL_BlendFactor srcColorFactor, SDL_BlendFactor dstColorFactor, SDL_BlendOperation colorOperation, SDL_BlendFactor srcAlphaFactor, SDL_BlendFactor dstAlphaFactor, SDL_BlendOperation alphaOperation) { return 0; }
bool SDL_ConvertAudioSamples(const SDL_AudioSpec *src_spec, const Uint8 *src_data, int src_len, const SDL_AudioSpec *dst_spec, Uint8 **dst_data, int *dst_len) { return 0; }
bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *renderer, SDL_Event *event) { return 0; }
bool SDL_ConvertPixels(int width, int height, SDL_PixelFormat src_format, const void *src, int src_pitch, SDL_PixelFormat dst_format, void *dst, int dst_pitch) { return 0; }
bool SDL_ConvertPixelsAndColorspace(int width, int height, SDL_PixelFormat src_format, SDL_Colorspace src_colorspace, SDL_PropertiesID src_properties, const void *src, int src_pitch, SDL_PixelFormat dst_format, SDL_Colorspace dst_colorspace, SDL_PropertiesID dst_properties, void *dst, int dst_pitch) { return 0; }
SDL_Surface * SDL_ConvertSurface(SDL_Surface *surface, SDL_PixelFormat format) { return 0; }
SDL_Surface * SDL_ConvertSurfaceAndColorspace(SDL_Surface *surface, SDL_PixelFormat format, SDL_Palette *palette, SDL_Colorspace colorspace, SDL_PropertiesID props) { return 0; }
bool SDL_CopyFile(const char *oldpath, const char *newpath) { return 0; }
void SDL_CopyGPUBufferToBuffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferLocation *source, const SDL_GPUBufferLocation *destination, Uint32 size, bool cycle) { (void)0; }
void SDL_CopyGPUTextureToTexture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureLocation *source, const SDL_GPUTextureLocation *destination, Uint32 w, Uint32 h, Uint32 d, bool cycle) { (void)0; }
bool SDL_CopyProperties(SDL_PropertiesID src, SDL_PropertiesID dst) { return 0; }
bool SDL_CopyStorageFile(SDL_Storage *storage, const char *oldpath, const char *newpath) { return 0; }
SDL_Cursor * SDL_CreateAnimatedCursor(SDL_CursorFrameInfo *frames, int frame_count, int hot_x, int hot_y) { return 0; }
SDL_AsyncIOQueue * SDL_CreateAsyncIOQueue(void) { return 0; }
SDL_AudioStream * SDL_CreateAudioStream(const SDL_AudioSpec *src_spec, const SDL_AudioSpec *dst_spec) { return 0; }
SDL_Cursor * SDL_CreateColorCursor(SDL_Surface *surface, int hot_x, int hot_y) { return 0; }
SDL_Cursor * SDL_CreateCursor(const Uint8 *data, const Uint8 *mask, int w, int h, int hot_x, int hot_y) { return 0; }
bool SDL_CreateDirectory(const char *path) { return 0; }
SDL_Environment * SDL_CreateEnvironment(bool populated) { return 0; }
SDL_GPUBuffer * SDL_CreateGPUBuffer(SDL_GPUDevice *device, const SDL_GPUBufferCreateInfo *createinfo) { return 0; }
SDL_GPUComputePipeline * SDL_CreateGPUComputePipeline(SDL_GPUDevice *device, const SDL_GPUComputePipelineCreateInfo *createinfo) { return 0; }
SDL_GPUDevice * SDL_CreateGPUDevice(SDL_GPUShaderFormat format_flags, bool debug_mode, const char *name) { return 0; }
SDL_GPUDevice * SDL_CreateGPUDeviceWithProperties(SDL_PropertiesID props) { return 0; }
SDL_GPUGraphicsPipeline * SDL_CreateGPUGraphicsPipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *createinfo) { return 0; }
SDL_GPURenderState * SDL_CreateGPURenderState(SDL_Renderer *renderer, const SDL_GPURenderStateCreateInfo *createinfo) { return 0; }
SDL_Renderer * SDL_CreateGPURenderer(SDL_GPUDevice *device, SDL_Window *window) { return 0; }
SDL_GPUSampler * SDL_CreateGPUSampler(SDL_GPUDevice *device, const SDL_GPUSamplerCreateInfo *createinfo) { return 0; }
SDL_GPUShader * SDL_CreateGPUShader(SDL_GPUDevice *device, const SDL_GPUShaderCreateInfo *createinfo) { return 0; }
SDL_GPUTexture * SDL_CreateGPUTexture(SDL_GPUDevice *device, const SDL_GPUTextureCreateInfo *createinfo) { return 0; }
SDL_GPUTransferBuffer * SDL_CreateGPUTransferBuffer(SDL_GPUDevice *device, const SDL_GPUTransferBufferCreateInfo *createinfo) { return 0; }
SDL_HapticEffectID SDL_CreateHapticEffect(SDL_Haptic *haptic, const SDL_HapticEffect *effect) { return 0; }
SDL_Palette * SDL_CreatePalette(int ncolors) { return 0; }
SDL_Window * SDL_CreatePopupWindow(SDL_Window *parent, int offset_x, int offset_y, int w, int h, SDL_WindowFlags flags) { return 0; }
SDL_PropertiesID SDL_CreateProperties(void) { return 0; }
SDL_Renderer * SDL_CreateRenderer(SDL_Window *window, const char *name) { return 0; }
SDL_Renderer * SDL_CreateRendererWithProperties(SDL_PropertiesID props) { return 0; }
SDL_Renderer * SDL_CreateSoftwareRenderer(SDL_Surface *surface) { return 0; }
bool SDL_CreateStorageDirectory(SDL_Storage *storage, const char *path) { return 0; }
SDL_Surface * SDL_CreateSurface(int width, int height, SDL_PixelFormat format) { return 0; }
SDL_Palette * SDL_CreateSurfacePalette(SDL_Surface *surface) { return 0; }
SDL_Texture * SDL_CreateTexture(SDL_Renderer *renderer, SDL_PixelFormat format, SDL_TextureAccess access, int w, int h) { return 0; }
SDL_Texture * SDL_CreateTextureFromSurface(SDL_Renderer *renderer, SDL_Surface *surface) { return 0; }
SDL_Texture * SDL_CreateTextureWithProperties(SDL_Renderer *renderer, SDL_PropertiesID props) { return 0; }
SDL_Tray * SDL_CreateTray(SDL_Surface *icon, const char *tooltip) { return 0; }
SDL_TrayMenu * SDL_CreateTrayMenu(SDL_Tray *tray) { return 0; }
SDL_TrayMenu * SDL_CreateTraySubmenu(SDL_TrayEntry *entry) { return 0; }
bool SDL_CreateWindowAndRenderer(const char *title, int width, int height, SDL_WindowFlags window_flags, SDL_Window **window, SDL_Renderer **renderer) { return 0; }
SDL_Window * SDL_CreateWindowWithProperties(SDL_PropertiesID props) { return 0; }
bool SDL_DateTimeToTime(const SDL_DateTime *dt, SDL_Time *ticks) { return 0; }
void SDL_Delay(Uint32 ms) { (void)0; }
void SDL_DelayNS(Uint64 ns) { (void)0; }
void SDL_DelayPrecise(Uint64 ns) { (void)0; }
void SDL_DestroyAsyncIOQueue(SDL_AsyncIOQueue *queue) { (void)0; }
void SDL_DestroyAudioStream(SDL_AudioStream *stream) { (void)0; }
void SDL_DestroyEnvironment(SDL_Environment *env) { (void)0; }
void SDL_DestroyGPUDevice(SDL_GPUDevice *device) { (void)0; }
void SDL_DestroyGPURenderState(SDL_GPURenderState *state) { (void)0; }
void SDL_DestroyHapticEffect(SDL_Haptic *haptic, SDL_HapticEffectID effect) { (void)0; }
void SDL_DestroyPalette(SDL_Palette *palette) { (void)0; }
void SDL_DestroyProperties(SDL_PropertiesID props) { (void)0; }
void SDL_DestroyRenderer(SDL_Renderer *renderer) { (void)0; }
void SDL_DestroyTexture(SDL_Texture *texture) { (void)0; }
void SDL_DestroyTray(SDL_Tray *tray) { (void)0; }
bool SDL_DestroyWindowSurface(SDL_Window *window) { return 0; }
bool SDL_DetachVirtualJoystick(SDL_JoystickID instance_id) { return 0; }
bool SDL_DisableScreenSaver(void) { return 0; }
void SDL_DispatchGPUCompute(SDL_GPUComputePass *compute_pass, Uint32 groupcount_x, Uint32 groupcount_y, Uint32 groupcount_z) { (void)0; }
void SDL_DispatchGPUComputeIndirect(SDL_GPUComputePass *compute_pass, SDL_GPUBuffer *buffer, Uint32 offset) { (void)0; }
void SDL_DownloadFromGPUBuffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferRegion *source, const SDL_GPUTransferBufferLocation *destination) { (void)0; }
void SDL_DownloadFromGPUTexture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureRegion *source, const SDL_GPUTextureTransferInfo *destination) { (void)0; }
void SDL_DrawGPUIndexedPrimitives(SDL_GPURenderPass *render_pass, Uint32 num_indices, Uint32 num_instances, Uint32 first_index, Sint32 vertex_offset, Uint32 first_instance) { (void)0; }
void SDL_DrawGPUIndexedPrimitivesIndirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count) { (void)0; }
void SDL_DrawGPUPrimitives(SDL_GPURenderPass *render_pass, Uint32 num_vertices, Uint32 num_instances, Uint32 first_vertex, Uint32 first_instance) { (void)0; }
void SDL_DrawGPUPrimitivesIndirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count) { (void)0; }
SDL_Surface * SDL_DuplicateSurface(SDL_Surface *surface) { return 0; }
SDL_EGLConfig SDL_EGL_GetCurrentConfig(void) { return 0; }
SDL_EGLDisplay SDL_EGL_GetCurrentDisplay(void) { return 0; }
SDL_FunctionPointer SDL_EGL_GetProcAddress(const char *proc) { return 0; }
SDL_EGLSurface SDL_EGL_GetWindowSurface(SDL_Window *window) { return 0; }
void SDL_EGL_SetAttributeCallbacks(SDL_EGLAttribArrayCallback platformAttribCallback, SDL_EGLIntArrayCallback surfaceAttribCallback, SDL_EGLIntArrayCallback contextAttribCallback, void *userdata) { (void)0; }
bool SDL_EnableScreenSaver(void) { return 0; }
void SDL_EndGPUComputePass(SDL_GPUComputePass *compute_pass) { (void)0; }
void SDL_EndGPUCopyPass(SDL_GPUCopyPass *copy_pass) { (void)0; }
void SDL_EndGPURenderPass(SDL_GPURenderPass *render_pass) { (void)0; }
int SDL_EnterAppMainCallbacks(int argc, char *argv[], SDL_AppInit_func appinit, SDL_AppIterate_func appiter, SDL_AppEvent_func appevent, SDL_AppQuit_func appquit) { return 0; }
bool SDL_EnumerateDirectory(const char *path, SDL_EnumerateDirectoryCallback callback, void *userdata) { return 0; }
bool SDL_EnumerateProperties(SDL_PropertiesID props, SDL_EnumeratePropertiesCallback callback, void *userdata) { return 0; }
bool SDL_EnumerateStorageDirectory(SDL_Storage *storage, const char *path, SDL_EnumerateDirectoryCallback callback, void *userdata) { return 0; }
bool SDL_EventEnabled(Uint32 type) { return 0; }
bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color) { return 0; }
bool SDL_FillSurfaceRects(SDL_Surface *dst, const SDL_Rect *rects, int count, Uint32 color) { return 0; }
void SDL_FilterEvents(SDL_EventFilter filter, void *userdata) { (void)0; }
bool SDL_FlashWindow(SDL_Window *window, SDL_FlashOperation operation) { return 0; }
bool SDL_FlipSurface(SDL_Surface *surface, SDL_FlipMode flip) { return 0; }
bool SDL_FlushAudioStream(SDL_AudioStream *stream) { return 0; }
void SDL_FlushEvent(Uint32 type) { (void)0; }
bool SDL_FlushIO(SDL_IOStream *context) { return 0; }
bool SDL_FlushRenderer(SDL_Renderer *renderer) { return 0; }
bool SDL_GL_ExtensionSupported(const char *extension) { return 0; }
SDL_GLContext SDL_GL_GetCurrentContext(void) { return 0; }
SDL_Window * SDL_GL_GetCurrentWindow(void) { return 0; }
bool SDL_GL_GetSwapInterval(int *interval) { return 0; }
void SDL_GL_ResetAttributes(void) { (void)0; }
bool SDL_GPUSupportsProperties(SDL_PropertiesID props) { return 0; }
bool SDL_GPUSupportsShaderFormats(SDL_GPUShaderFormat format_flags, const char *name) { return 0; }
Uint32 SDL_GPUTextureFormatTexelBlockSize(SDL_GPUTextureFormat format) { return 0; }
bool SDL_GPUTextureSupportsFormat(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage) { return 0; }
bool SDL_GPUTextureSupportsSampleCount(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUSampleCount sample_count) { return 0; }
void SDL_GUIDToString(SDL_GUID guid, char *pszGUID, int cbGUID) { (void)0; }
bool SDL_GamepadConnected(SDL_Gamepad *gamepad) { return 0; }
bool SDL_GamepadEventsEnabled(void) { return 0; }
bool SDL_GamepadHasAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis) { return 0; }
bool SDL_GamepadHasButton(SDL_Gamepad *gamepad, SDL_GamepadButton button) { return 0; }
bool SDL_GamepadHasSensor(SDL_Gamepad *gamepad, SDL_SensorType type) { return 0; }
bool SDL_GamepadSensorEnabled(SDL_Gamepad *gamepad, SDL_SensorType type) { return 0; }
void SDL_GenerateMipmapsForGPUTexture(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *texture) { (void)0; }
const char * SDL_GetAppMetadataProperty(const char *name) { return 0; }
bool SDL_GetAsyncIOResult(SDL_AsyncIOQueue *queue, SDL_AsyncIOOutcome *outcome) { return 0; }
Sint64 SDL_GetAsyncIOSize(SDL_AsyncIO *asyncio) { return 0; }
int * SDL_GetAudioDeviceChannelMap(SDL_AudioDeviceID devid, int *count) { return 0; }
bool SDL_GetAudioDeviceFormat(SDL_AudioDeviceID devid, SDL_AudioSpec *spec, int *sample_frames) { return 0; }
float SDL_GetAudioDeviceGain(SDL_AudioDeviceID devid) { return 0; }
const char * SDL_GetAudioDeviceName(SDL_AudioDeviceID devid) { return 0; }
const char * SDL_GetAudioDriver(int index) { return 0; }
const char * SDL_GetAudioFormatName(SDL_AudioFormat format) { return 0; }
SDL_AudioDeviceID * SDL_GetAudioPlaybackDevices(int *count) { return 0; }
SDL_AudioDeviceID * SDL_GetAudioRecordingDevices(int *count) { return 0; }
int SDL_GetAudioStreamAvailable(SDL_AudioStream *stream) { return 0; }
int SDL_GetAudioStreamData(SDL_AudioStream *stream, void *buf, int len) { return 0; }
SDL_AudioDeviceID SDL_GetAudioStreamDevice(SDL_AudioStream *stream) { return 0; }
bool SDL_GetAudioStreamFormat(SDL_AudioStream *stream, SDL_AudioSpec *src_spec, SDL_AudioSpec *dst_spec) { return 0; }
float SDL_GetAudioStreamFrequencyRatio(SDL_AudioStream *stream) { return 0; }
float SDL_GetAudioStreamGain(SDL_AudioStream *stream) { return 0; }
int * SDL_GetAudioStreamInputChannelMap(SDL_AudioStream *stream, int *count) { return 0; }
int * SDL_GetAudioStreamOutputChannelMap(SDL_AudioStream *stream, int *count) { return 0; }
SDL_PropertiesID SDL_GetAudioStreamProperties(SDL_AudioStream *stream) { return 0; }
int SDL_GetAudioStreamQueued(SDL_AudioStream *stream) { return 0; }
const char * SDL_GetBasePath(void) { return 0; }
bool SDL_GetBooleanProperty(SDL_PropertiesID props, const char *name, bool default_value) { return 0; }
int SDL_GetCPUCacheLineSize(void) { return 0; }
const char * SDL_GetCameraDriver(int index) { return 0; }
bool SDL_GetCameraFormat(SDL_Camera *camera, SDL_CameraSpec *spec) { return 0; }
SDL_CameraID SDL_GetCameraID(SDL_Camera *camera) { return 0; }
const char * SDL_GetCameraName(SDL_CameraID instance_id) { return 0; }
SDL_CameraPermissionState SDL_GetCameraPermissionState(SDL_Camera *camera) { return 0; }
SDL_CameraPosition SDL_GetCameraPosition(SDL_CameraID instance_id) { return 0; }
SDL_PropertiesID SDL_GetCameraProperties(SDL_Camera *camera) { return 0; }
SDL_CameraSpec ** SDL_GetCameraSupportedFormats(SDL_CameraID instance_id, int *count) { return 0; }
SDL_CameraID * SDL_GetCameras(int *count) { return 0; }
void * SDL_GetClipboardData(const char *mime_type, size_t *size) { return 0; }
char ** SDL_GetClipboardMimeTypes(size_t *num_mime_types) { return 0; }
const char * SDL_GetCurrentAudioDriver(void) { return 0; }
const char * SDL_GetCurrentCameraDriver(void) { return 0; }
char * SDL_GetCurrentDirectory(void) { return 0; }
SDL_DisplayOrientation SDL_GetCurrentDisplayOrientation(SDL_DisplayID displayID) { return 0; }
bool SDL_GetCurrentRenderOutputSize(SDL_Renderer *renderer, int *w, int *h) { return 0; }
bool SDL_GetCurrentTime(SDL_Time *ticks) { return 0; }
bool SDL_GetDateTimeLocalePreferences(SDL_DateFormat *dateFormat, SDL_TimeFormat *timeFormat) { return 0; }
int SDL_GetDayOfWeek(int year, int month, int day) { return 0; }
int SDL_GetDayOfYear(int year, int month, int day) { return 0; }
int SDL_GetDaysInMonth(int year, int month) { return 0; }
SDL_LogOutputFunction SDL_GetDefaultLogOutputFunction(void) { return 0; }
bool SDL_GetDefaultTextureScaleMode(SDL_Renderer *renderer, SDL_ScaleMode *scale_mode) { return 0; }
float SDL_GetDisplayContentScale(SDL_DisplayID displayID) { return 0; }
SDL_DisplayID SDL_GetDisplayForPoint(const SDL_Point *point) { return 0; }
SDL_DisplayID SDL_GetDisplayForRect(const SDL_Rect *rect) { return 0; }
SDL_PropertiesID SDL_GetDisplayProperties(SDL_DisplayID displayID) { return 0; }
bool SDL_GetDisplayUsableBounds(SDL_DisplayID displayID, SDL_Rect *rect) { return 0; }
SDL_Environment * SDL_GetEnvironment(void) { return 0; }
const char * SDL_GetEnvironmentVariable(SDL_Environment *env, const char *name) { return 0; }
char ** SDL_GetEnvironmentVariables(SDL_Environment *env) { return 0; }
int SDL_GetEventDescription(const SDL_Event *event, char *buf, int buflen) { return 0; }
bool SDL_GetEventFilter(SDL_EventFilter *filter, void **userdata) { return 0; }
float SDL_GetFloatProperty(SDL_PropertiesID props, const char *name, float default_value) { return 0; }
const char * SDL_GetGPUDeviceDriver(SDL_GPUDevice *device) { return 0; }
SDL_PropertiesID SDL_GetGPUDeviceProperties(SDL_GPUDevice *device) { return 0; }
const char * SDL_GetGPUDriver(int index) { return 0; }
SDL_GPUDevice * SDL_GetGPURendererDevice(SDL_Renderer *renderer) { return 0; }
SDL_GPUShaderFormat SDL_GetGPUShaderFormats(SDL_GPUDevice *device) { return 0; }
SDL_GPUTextureFormat SDL_GetGPUSwapchainTextureFormat(SDL_GPUDevice *device, SDL_Window *window) { return 0; }
SDL_GPUTextureFormat SDL_GetGPUTextureFormatFromPixelFormat(SDL_PixelFormat format) { return 0; }
const char * SDL_GetGamepadAppleSFSymbolsNameForAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis) { return 0; }
const char * SDL_GetGamepadAppleSFSymbolsNameForButton(SDL_Gamepad *gamepad, SDL_GamepadButton button) { return 0; }
Sint16 SDL_GetGamepadAxis(SDL_Gamepad *gamepad, SDL_GamepadAxis axis) { return 0; }
SDL_GamepadAxis SDL_GetGamepadAxisFromString(const char *str) { return 0; }
SDL_GamepadBinding ** SDL_GetGamepadBindings(SDL_Gamepad *gamepad, int *count) { return 0; }
bool SDL_GetGamepadButton(SDL_Gamepad *gamepad, SDL_GamepadButton button) { return 0; }
SDL_GamepadButton SDL_GetGamepadButtonFromString(const char *str) { return 0; }
SDL_GamepadButtonLabel SDL_GetGamepadButtonLabel(SDL_Gamepad *gamepad, SDL_GamepadButton button) { return 0; }
SDL_GamepadButtonLabel SDL_GetGamepadButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) { return 0; }
SDL_JoystickConnectionState SDL_GetGamepadConnectionState(SDL_Gamepad *gamepad) { return 0; }
Uint16 SDL_GetGamepadFirmwareVersion(SDL_Gamepad *gamepad) { return 0; }
SDL_Gamepad * SDL_GetGamepadFromID(SDL_JoystickID instance_id) { return 0; }
SDL_Gamepad * SDL_GetGamepadFromPlayerIndex(int player_index) { return 0; }
SDL_GUID SDL_GetGamepadGUIDForID(SDL_JoystickID instance_id) { SDL_GUID r; memset(&r, 0, sizeof r); return r; }
SDL_JoystickID SDL_GetGamepadID(SDL_Gamepad *gamepad) { return 0; }
SDL_Joystick * SDL_GetGamepadJoystick(SDL_Gamepad *gamepad) { return 0; }
char * SDL_GetGamepadMapping(SDL_Gamepad *gamepad) { return 0; }
char * SDL_GetGamepadMappingForGUID(SDL_GUID guid) { return 0; }
char * SDL_GetGamepadMappingForID(SDL_JoystickID instance_id) { return 0; }
char ** SDL_GetGamepadMappings(int *count) { return 0; }
const char * SDL_GetGamepadName(SDL_Gamepad *gamepad) { return 0; }
const char * SDL_GetGamepadNameForID(SDL_JoystickID instance_id) { return 0; }
const char * SDL_GetGamepadPath(SDL_Gamepad *gamepad) { return 0; }
const char * SDL_GetGamepadPathForID(SDL_JoystickID instance_id) { return 0; }
int SDL_GetGamepadPlayerIndex(SDL_Gamepad *gamepad) { return 0; }
int SDL_GetGamepadPlayerIndexForID(SDL_JoystickID instance_id) { return 0; }
SDL_PowerState SDL_GetGamepadPowerInfo(SDL_Gamepad *gamepad, int *percent) { return 0; }
Uint16 SDL_GetGamepadProduct(SDL_Gamepad *gamepad) { return 0; }
Uint16 SDL_GetGamepadProductForID(SDL_JoystickID instance_id) { return 0; }
Uint16 SDL_GetGamepadProductVersion(SDL_Gamepad *gamepad) { return 0; }
Uint16 SDL_GetGamepadProductVersionForID(SDL_JoystickID instance_id) { return 0; }
SDL_PropertiesID SDL_GetGamepadProperties(SDL_Gamepad *gamepad) { return 0; }
bool SDL_GetGamepadSensorData(SDL_Gamepad *gamepad, SDL_SensorType type, float *data, int num_values) { return 0; }
float SDL_GetGamepadSensorDataRate(SDL_Gamepad *gamepad, SDL_SensorType type) { return 0; }
const char * SDL_GetGamepadSerial(SDL_Gamepad *gamepad) { return 0; }
Uint64 SDL_GetGamepadSteamHandle(SDL_Gamepad *gamepad) { return 0; }
const char * SDL_GetGamepadStringForAxis(SDL_GamepadAxis axis) { return 0; }
const char * SDL_GetGamepadStringForButton(SDL_GamepadButton button) { return 0; }
const char * SDL_GetGamepadStringForType(SDL_GamepadType type) { return 0; }
bool SDL_GetGamepadTouchpadFinger(SDL_Gamepad *gamepad, int touchpad, int finger, bool *down, float *x, float *y, float *pressure) { return 0; }
SDL_GamepadType SDL_GetGamepadType(SDL_Gamepad *gamepad) { return 0; }
SDL_GamepadType SDL_GetGamepadTypeForID(SDL_JoystickID instance_id) { return 0; }
SDL_GamepadType SDL_GetGamepadTypeFromString(const char *str) { return 0; }
Uint16 SDL_GetGamepadVendor(SDL_Gamepad *gamepad) { return 0; }
Uint16 SDL_GetGamepadVendorForID(SDL_JoystickID instance_id) { return 0; }
SDL_JoystickID * SDL_GetGamepads(int *count) { return 0; }
SDL_PropertiesID SDL_GetGlobalProperties(void) { return 0; }
SDL_Window * SDL_GetGrabbedWindow(void) { return 0; }
bool SDL_GetHapticEffectStatus(SDL_Haptic *haptic, SDL_HapticEffectID effect) { return 0; }
Uint32 SDL_GetHapticFeatures(SDL_Haptic *haptic) { return 0; }
SDL_Haptic * SDL_GetHapticFromID(SDL_HapticID instance_id) { return 0; }
SDL_HapticID SDL_GetHapticID(SDL_Haptic *haptic) { return 0; }
const char * SDL_GetHapticName(SDL_Haptic *haptic) { return 0; }
const char * SDL_GetHapticNameForID(SDL_HapticID instance_id) { return 0; }
SDL_HapticID * SDL_GetHaptics(int *count) { return 0; }
const char * SDL_GetHint(const char *name) { return 0; }
bool SDL_GetHintBoolean(const char *name, bool default_value) { return 0; }
SDL_PropertiesID SDL_GetIOProperties(SDL_IOStream *context) { return 0; }
Sint64 SDL_GetIOSize(SDL_IOStream *context) { return 0; }
SDL_IOStatus SDL_GetIOStatus(SDL_IOStream *context) { return 0; }
Sint16 SDL_GetJoystickAxis(SDL_Joystick *joystick, int axis) { return 0; }
bool SDL_GetJoystickAxisInitialState(SDL_Joystick *joystick, int axis, Sint16 *state) { return 0; }
bool SDL_GetJoystickBall(SDL_Joystick *joystick, int ball, int *dx, int *dy) { return 0; }
bool SDL_GetJoystickButton(SDL_Joystick *joystick, int button) { return 0; }
SDL_JoystickConnectionState SDL_GetJoystickConnectionState(SDL_Joystick *joystick) { return 0; }
Uint16 SDL_GetJoystickFirmwareVersion(SDL_Joystick *joystick) { return 0; }
SDL_Joystick * SDL_GetJoystickFromID(SDL_JoystickID instance_id) { return 0; }
SDL_Joystick * SDL_GetJoystickFromPlayerIndex(int player_index) { return 0; }
SDL_GUID SDL_GetJoystickGUID(SDL_Joystick *joystick) { SDL_GUID r; memset(&r, 0, sizeof r); return r; }
SDL_GUID SDL_GetJoystickGUIDForID(SDL_JoystickID instance_id) { SDL_GUID r; memset(&r, 0, sizeof r); return r; }
void SDL_GetJoystickGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16) { (void)0; }
Uint8 SDL_GetJoystickHat(SDL_Joystick *joystick, int hat) { return 0; }
SDL_JoystickID SDL_GetJoystickID(SDL_Joystick *joystick) { return 0; }
const char * SDL_GetJoystickName(SDL_Joystick *joystick) { return 0; }
const char * SDL_GetJoystickNameForID(SDL_JoystickID instance_id) { return 0; }
const char * SDL_GetJoystickPath(SDL_Joystick *joystick) { return 0; }
const char * SDL_GetJoystickPathForID(SDL_JoystickID instance_id) { return 0; }
int SDL_GetJoystickPlayerIndex(SDL_Joystick *joystick) { return 0; }
int SDL_GetJoystickPlayerIndexForID(SDL_JoystickID instance_id) { return 0; }
SDL_PowerState SDL_GetJoystickPowerInfo(SDL_Joystick *joystick, int *percent) { return 0; }
Uint16 SDL_GetJoystickProduct(SDL_Joystick *joystick) { return 0; }
Uint16 SDL_GetJoystickProductForID(SDL_JoystickID instance_id) { return 0; }
Uint16 SDL_GetJoystickProductVersion(SDL_Joystick *joystick) { return 0; }
Uint16 SDL_GetJoystickProductVersionForID(SDL_JoystickID instance_id) { return 0; }
SDL_PropertiesID SDL_GetJoystickProperties(SDL_Joystick *joystick) { return 0; }
const char * SDL_GetJoystickSerial(SDL_Joystick *joystick) { return 0; }
SDL_JoystickType SDL_GetJoystickType(SDL_Joystick *joystick) { return 0; }
SDL_JoystickType SDL_GetJoystickTypeForID(SDL_JoystickID instance_id) { return 0; }
Uint16 SDL_GetJoystickVendor(SDL_Joystick *joystick) { return 0; }
Uint16 SDL_GetJoystickVendorForID(SDL_JoystickID instance_id) { return 0; }
SDL_JoystickID * SDL_GetJoysticks(int *count) { return 0; }
SDL_Keycode SDL_GetKeyFromName(const char *name) { return 0; }
SDL_Window * SDL_GetKeyboardFocus(void) { return 0; }
const char * SDL_GetKeyboardNameForID(SDL_KeyboardID instance_id) { return 0; }
SDL_KeyboardID * SDL_GetKeyboards(int *count) { return 0; }
void SDL_GetLogOutputFunction(SDL_LogOutputFunction *callback, void **userdata) { (void)0; }
SDL_LogPriority SDL_GetLogPriority(int category) { return 0; }
bool SDL_GetMasksForPixelFormat(SDL_PixelFormat format, int *bpp, Uint32 *Rmask, Uint32 *Gmask, Uint32 *Bmask, Uint32 *Amask) { return 0; }
int SDL_GetMaxHapticEffects(SDL_Haptic *haptic) { return 0; }
int SDL_GetMaxHapticEffectsPlaying(SDL_Haptic *haptic) { return 0; }
void SDL_GetMemoryFunctions(SDL_malloc_func *malloc_func, SDL_calloc_func *calloc_func, SDL_realloc_func *realloc_func, SDL_free_func *free_func) { (void)0; }
SDL_MouseID * SDL_GetMice(int *count) { return 0; }
SDL_Window * SDL_GetMouseFocus(void) { return 0; }
const char * SDL_GetMouseNameForID(SDL_MouseID instance_id) { return 0; }
SDL_DisplayOrientation SDL_GetNaturalDisplayOrientation(SDL_DisplayID displayID) { return 0; }
int SDL_GetNumAllocations(void) { return 0; }
int SDL_GetNumAudioDrivers(void) { return 0; }
int SDL_GetNumCameraDrivers(void) { return 0; }
int SDL_GetNumGPUDrivers(void) { return 0; }
int SDL_GetNumGamepadTouchpadFingers(SDL_Gamepad *gamepad, int touchpad) { return 0; }
int SDL_GetNumGamepadTouchpads(SDL_Gamepad *gamepad) { return 0; }
int SDL_GetNumHapticAxes(SDL_Haptic *haptic) { return 0; }
int SDL_GetNumJoystickAxes(SDL_Joystick *joystick) { return 0; }
int SDL_GetNumJoystickBalls(SDL_Joystick *joystick) { return 0; }
int SDL_GetNumJoystickButtons(SDL_Joystick *joystick) { return 0; }
int SDL_GetNumJoystickHats(SDL_Joystick *joystick) { return 0; }
int SDL_GetNumLogicalCPUCores(void) { return 0; }
int SDL_GetNumRenderDrivers(void) { return 0; }
int SDL_GetNumVideoDrivers(void) { return 0; }
Sint64 SDL_GetNumberProperty(SDL_PropertiesID props, const char *name, Sint64 default_value) { return 0; }
void SDL_GetOriginalMemoryFunctions(SDL_malloc_func *malloc_func, SDL_calloc_func *calloc_func, SDL_realloc_func *realloc_func, SDL_free_func *free_func) { (void)0; }
bool SDL_GetPathInfo(const char *path, SDL_PathInfo *info) { return 0; }
SDL_PenDeviceType SDL_GetPenDeviceType(SDL_PenID instance_id) { return 0; }
Uint64 SDL_GetPerformanceCounter(void) { return 0; }
Uint64 SDL_GetPerformanceFrequency(void) { return 0; }
SDL_PixelFormat SDL_GetPixelFormatForMasks(int bpp, Uint32 Rmask, Uint32 Gmask, Uint32 Bmask, Uint32 Amask) { return 0; }
SDL_PixelFormat SDL_GetPixelFormatFromGPUTextureFormat(SDL_GPUTextureFormat format) { return 0; }
const char * SDL_GetPixelFormatName(SDL_PixelFormat format) { return 0; }
SDL_PowerState SDL_GetPowerInfo(int *seconds, int *percent) { return 0; }
char * SDL_GetPrefPath(const char *org, const char *app) { return 0; }
SDL_Locale ** SDL_GetPreferredLocales(int *count) { return 0; }
char * SDL_GetPrimarySelectionText(void) { return 0; }
SDL_PropertyType SDL_GetPropertyType(SDL_PropertiesID props, const char *name) { return 0; }
void SDL_GetRGB(Uint32 pixelvalue, const SDL_PixelFormatDetails *format, const SDL_Palette *palette, Uint8 *r, Uint8 *g, Uint8 *b) { (void)0; }
void SDL_GetRGBA(Uint32 pixelvalue, const SDL_PixelFormatDetails *format, const SDL_Palette *palette, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a) { (void)0; }
SDL_GamepadType SDL_GetRealGamepadType(SDL_Gamepad *gamepad) { return 0; }
SDL_GamepadType SDL_GetRealGamepadTypeForID(SDL_JoystickID instance_id) { return 0; }
bool SDL_GetRectAndLineIntersection(const SDL_Rect *rect, int *X1, int *Y1, int *X2, int *Y2) { return 0; }
bool SDL_GetRectAndLineIntersectionFloat(const SDL_FRect *rect, float *X1, float *Y1, float *X2, float *Y2) { return 0; }
bool SDL_GetRectEnclosingPoints(const SDL_Point *points, int count, const SDL_Rect *clip, SDL_Rect *result) { return 0; }
bool SDL_GetRectEnclosingPointsFloat(const SDL_FPoint *points, int count, const SDL_FRect *clip, SDL_FRect *result) { return 0; }
bool SDL_GetRectIntersection(const SDL_Rect *A, const SDL_Rect *B, SDL_Rect *result) { return 0; }
bool SDL_GetRectIntersectionFloat(const SDL_FRect *A, const SDL_FRect *B, SDL_FRect *result) { return 0; }
bool SDL_GetRectUnion(const SDL_Rect *A, const SDL_Rect *B, SDL_Rect *result) { return 0; }
bool SDL_GetRectUnionFloat(const SDL_FRect *A, const SDL_FRect *B, SDL_FRect *result) { return 0; }
SDL_MouseButtonFlags SDL_GetRelativeMouseState(float *x, float *y) { return 0; }
bool SDL_GetRenderClipRect(SDL_Renderer *renderer, SDL_Rect *rect) { return 0; }
bool SDL_GetRenderColorScale(SDL_Renderer *renderer, float *scale) { return 0; }
bool SDL_GetRenderDrawBlendMode(SDL_Renderer *renderer, SDL_BlendMode *blendMode) { return 0; }
bool SDL_GetRenderDrawColor(SDL_Renderer *renderer, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a) { return 0; }
bool SDL_GetRenderDrawColorFloat(SDL_Renderer *renderer, float *r, float *g, float *b, float *a) { return 0; }
const char * SDL_GetRenderDriver(int index) { return 0; }
bool SDL_GetRenderLogicalPresentation(SDL_Renderer *renderer, int *w, int *h, SDL_RendererLogicalPresentation *mode) { return 0; }
bool SDL_GetRenderLogicalPresentationRect(SDL_Renderer *renderer, SDL_FRect *rect) { return 0; }
void * SDL_GetRenderMetalCommandEncoder(SDL_Renderer *renderer) { return 0; }
void * SDL_GetRenderMetalLayer(SDL_Renderer *renderer) { return 0; }
bool SDL_GetRenderOutputSize(SDL_Renderer *renderer, int *w, int *h) { return 0; }
bool SDL_GetRenderSafeArea(SDL_Renderer *renderer, SDL_Rect *rect) { return 0; }
bool SDL_GetRenderScale(SDL_Renderer *renderer, float *scaleX, float *scaleY) { return 0; }
SDL_Texture * SDL_GetRenderTarget(SDL_Renderer *renderer) { return 0; }
bool SDL_GetRenderTextureAddressMode(SDL_Renderer *renderer, SDL_TextureAddressMode *u_mode, SDL_TextureAddressMode *v_mode) { return 0; }
bool SDL_GetRenderVSync(SDL_Renderer *renderer, int *vsync) { return 0; }
bool SDL_GetRenderViewport(SDL_Renderer *renderer, SDL_Rect *rect) { return 0; }
SDL_Window * SDL_GetRenderWindow(SDL_Renderer *renderer) { return 0; }
SDL_Renderer * SDL_GetRenderer(SDL_Window *window) { return 0; }
SDL_Renderer * SDL_GetRendererFromTexture(SDL_Texture *texture) { return 0; }
const char * SDL_GetRendererName(SDL_Renderer *renderer) { return 0; }
SDL_PropertiesID SDL_GetRendererProperties(SDL_Renderer *renderer) { return 0; }
const char * SDL_GetRevision(void) { return 0; }
size_t SDL_GetSIMDAlignment(void) { return 0; }
SDL_Sandbox SDL_GetSandbox(void) { return 0; }
SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key, SDL_Keymod *modstate) { return 0; }
SDL_Scancode SDL_GetScancodeFromName(const char *name) { return 0; }
const char * SDL_GetScancodeName(SDL_Scancode scancode) { return 0; }
bool SDL_GetSensorData(SDL_Sensor *sensor, float *data, int num_values) { return 0; }
SDL_Sensor * SDL_GetSensorFromID(SDL_SensorID instance_id) { return 0; }
SDL_SensorID SDL_GetSensorID(SDL_Sensor *sensor) { return 0; }
const char * SDL_GetSensorName(SDL_Sensor *sensor) { return 0; }
const char * SDL_GetSensorNameForID(SDL_SensorID instance_id) { return 0; }
int SDL_GetSensorNonPortableType(SDL_Sensor *sensor) { return 0; }
int SDL_GetSensorNonPortableTypeForID(SDL_SensorID instance_id) { return 0; }
SDL_PropertiesID SDL_GetSensorProperties(SDL_Sensor *sensor) { return 0; }
SDL_SensorType SDL_GetSensorType(SDL_Sensor *sensor) { return 0; }
SDL_SensorType SDL_GetSensorTypeForID(SDL_SensorID instance_id) { return 0; }
SDL_SensorID * SDL_GetSensors(int *count) { return 0; }
int SDL_GetSilenceValueForFormat(SDL_AudioFormat format) { return 0; }
bool SDL_GetStorageFileSize(SDL_Storage *storage, const char *path, Uint64 *length) { return 0; }
bool SDL_GetStoragePathInfo(SDL_Storage *storage, const char *path, SDL_PathInfo *info) { return 0; }
Uint64 SDL_GetStorageSpaceRemaining(SDL_Storage *storage) { return 0; }
const char * SDL_GetStringProperty(SDL_PropertiesID props, const char *name, const char *default_value) { return 0; }
bool SDL_GetSurfaceAlphaMod(SDL_Surface *surface, Uint8 *alpha) { return 0; }
bool SDL_GetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode *blendMode) { return 0; }
bool SDL_GetSurfaceClipRect(SDL_Surface *surface, SDL_Rect *rect) { return 0; }
bool SDL_GetSurfaceColorKey(SDL_Surface *surface, Uint32 *key) { return 0; }
bool SDL_GetSurfaceColorMod(SDL_Surface *surface, Uint8 *r, Uint8 *g, Uint8 *b) { return 0; }
SDL_Colorspace SDL_GetSurfaceColorspace(SDL_Surface *surface) { return 0; }
SDL_Surface ** SDL_GetSurfaceImages(SDL_Surface *surface, int *count) { return 0; }
SDL_Palette * SDL_GetSurfacePalette(SDL_Surface *surface) { return 0; }
SDL_PropertiesID SDL_GetSurfaceProperties(SDL_Surface *surface) { return 0; }
int SDL_GetSystemPageSize(void) { return 0; }
int SDL_GetSystemRAM(void) { return 0; }
SDL_SystemTheme SDL_GetSystemTheme(void) { return 0; }
void * SDL_GetTLS(SDL_TLSID *id) { return 0; }
bool SDL_GetTextInputArea(SDL_Window *window, SDL_Rect *rect, int *cursor) { return 0; }
bool SDL_GetTextureAlphaMod(SDL_Texture *texture, Uint8 *alpha) { return 0; }
bool SDL_GetTextureAlphaModFloat(SDL_Texture *texture, float *alpha) { return 0; }
bool SDL_GetTextureBlendMode(SDL_Texture *texture, SDL_BlendMode *blendMode) { return 0; }
bool SDL_GetTextureColorMod(SDL_Texture *texture, Uint8 *r, Uint8 *g, Uint8 *b) { return 0; }
bool SDL_GetTextureColorModFloat(SDL_Texture *texture, float *r, float *g, float *b) { return 0; }
SDL_Palette * SDL_GetTexturePalette(SDL_Texture *texture) { return 0; }
SDL_PropertiesID SDL_GetTextureProperties(SDL_Texture *texture) { return 0; }
bool SDL_GetTextureScaleMode(SDL_Texture *texture, SDL_ScaleMode *scaleMode) { return 0; }
bool SDL_GetTextureSize(SDL_Texture *texture, float *w, float *h) { return 0; }
Uint64 SDL_GetTicks(void) { return 0; }
const char * SDL_GetTouchDeviceName(SDL_TouchID touchID) { return 0; }
SDL_TouchDeviceType SDL_GetTouchDeviceType(SDL_TouchID touchID) { return 0; }
SDL_TouchID * SDL_GetTouchDevices(int *count) { return 0; }
SDL_Finger ** SDL_GetTouchFingers(SDL_TouchID touchID, int *count) { return 0; }
const SDL_TrayEntry ** SDL_GetTrayEntries(SDL_TrayMenu *menu, int *count) { return 0; }
bool SDL_GetTrayEntryChecked(SDL_TrayEntry *entry) { return 0; }
bool SDL_GetTrayEntryEnabled(SDL_TrayEntry *entry) { return 0; }
const char * SDL_GetTrayEntryLabel(SDL_TrayEntry *entry) { return 0; }
SDL_TrayMenu * SDL_GetTrayEntryParent(SDL_TrayEntry *entry) { return 0; }
SDL_TrayMenu * SDL_GetTrayMenu(SDL_Tray *tray) { return 0; }
SDL_TrayEntry * SDL_GetTrayMenuParentEntry(SDL_TrayMenu *menu) { return 0; }
SDL_Tray * SDL_GetTrayMenuParentTray(SDL_TrayMenu *menu) { return 0; }
SDL_TrayMenu * SDL_GetTraySubmenu(SDL_TrayEntry *entry) { return 0; }
const char * SDL_GetUserFolder(SDL_Folder folder) { return 0; }
int SDL_GetVersion(void) { return 0; }
const char * SDL_GetVideoDriver(int index) { return 0; }
bool SDL_GetWindowAspectRatio(SDL_Window *window, float *min_aspect, float *max_aspect) { return 0; }
bool SDL_GetWindowBordersSize(SDL_Window *window, int *top, int *left, int *bottom, int *right) { return 0; }
float SDL_GetWindowDisplayScale(SDL_Window *window) { return 0; }
SDL_Window * SDL_GetWindowFromID(SDL_WindowID id) { return 0; }
void * SDL_GetWindowICCProfile(SDL_Window *window, size_t *size) { return 0; }
SDL_WindowID SDL_GetWindowID(SDL_Window *window) { return 0; }
bool SDL_GetWindowKeyboardGrab(SDL_Window *window) { return 0; }
bool SDL_GetWindowMaximumSize(SDL_Window *window, int *w, int *h) { return 0; }
bool SDL_GetWindowMinimumSize(SDL_Window *window, int *w, int *h) { return 0; }
bool SDL_GetWindowMouseGrab(SDL_Window *window) { return 0; }
const SDL_Rect * SDL_GetWindowMouseRect(SDL_Window *window) { return 0; }
float SDL_GetWindowOpacity(SDL_Window *window) { return 0; }
SDL_Window * SDL_GetWindowParent(SDL_Window *window) { return 0; }
SDL_PixelFormat SDL_GetWindowPixelFormat(SDL_Window *window) { return 0; }
SDL_ProgressState SDL_GetWindowProgressState(SDL_Window *window) { return 0; }
float SDL_GetWindowProgressValue(SDL_Window *window) { return 0; }
bool SDL_GetWindowRelativeMouseMode(SDL_Window *window) { return 0; }
bool SDL_GetWindowSafeArea(SDL_Window *window, SDL_Rect *rect) { return 0; }
bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h) { return 0; }
SDL_Surface * SDL_GetWindowSurface(SDL_Window *window) { return 0; }
bool SDL_GetWindowSurfaceVSync(SDL_Window *window, int *vsync) { return 0; }
const char * SDL_GetWindowTitle(SDL_Window *window) { return 0; }
SDL_Window ** SDL_GetWindows(int *count) { return 0; }
char ** SDL_GlobDirectory(const char *path, const char *pattern, SDL_GlobFlags flags, int *count) { return 0; }
char ** SDL_GlobStorageDirectory(SDL_Storage *storage, const char *path, const char *pattern, SDL_GlobFlags flags, int *count) { return 0; }
bool SDL_HapticEffectSupported(SDL_Haptic *haptic, const SDL_HapticEffect *effect) { return 0; }
bool SDL_HapticRumbleSupported(SDL_Haptic *haptic) { return 0; }
bool SDL_HasARMSIMD(void) { return 0; }
bool SDL_HasAVX(void) { return 0; }
bool SDL_HasAVX2(void) { return 0; }
bool SDL_HasAVX512F(void) { return 0; }
bool SDL_HasAltiVec(void) { return 0; }
bool SDL_HasClipboardData(const char *mime_type) { return 0; }
bool SDL_HasClipboardText(void) { return 0; }
bool SDL_HasEvent(Uint32 type) { return 0; }
bool SDL_HasEvents(Uint32 minType, Uint32 maxType) { return 0; }
bool SDL_HasGamepad(void) { return 0; }
bool SDL_HasJoystick(void) { return 0; }
bool SDL_HasKeyboard(void) { return 0; }
bool SDL_HasLASX(void) { return 0; }
bool SDL_HasLSX(void) { return 0; }
bool SDL_HasMMX(void) { return 0; }
bool SDL_HasMouse(void) { return 0; }
bool SDL_HasNEON(void) { return 0; }
bool SDL_HasPrimarySelectionText(void) { return 0; }
bool SDL_HasProperty(SDL_PropertiesID props, const char *name) { return 0; }
bool SDL_HasRectIntersection(const SDL_Rect *A, const SDL_Rect *B) { return 0; }
bool SDL_HasRectIntersectionFloat(const SDL_FRect *A, const SDL_FRect *B) { return 0; }
bool SDL_HasSSE(void) { return 0; }
bool SDL_HasSSE2(void) { return 0; }
bool SDL_HasSSE3(void) { return 0; }
bool SDL_HasSSE41(void) { return 0; }
bool SDL_HasSSE42(void) { return 0; }
bool SDL_HideWindow(SDL_Window *window) { return 0; }
SDL_IOStream * SDL_IOFromConstMem(const void *mem, size_t size) { return 0; }
SDL_IOStream * SDL_IOFromDynamicMem(void) { return 0; }
SDL_IOStream * SDL_IOFromFile(const char *file, const char *mode) { return 0; }
SDL_IOStream * SDL_IOFromMem(void *mem, size_t size) { return 0; }
size_t SDL_IOprintf(SDL_IOStream *context, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { return 0; }
size_t SDL_IOvprintf(SDL_IOStream *context, SDL_PRINTF_FORMAT_STRING const char *fmt, va_list ap) SDL_PRINTF_VARARG_FUNCV(2) { return 0; }
bool SDL_InitHapticRumble(SDL_Haptic *haptic) { return 0; }
bool SDL_InitSubSystem(SDL_InitFlags flags) { return 0; }
void SDL_InsertGPUDebugLabel(SDL_GPUCommandBuffer *command_buffer, const char *text) { (void)0; }
SDL_TrayEntry * SDL_InsertTrayEntryAt(SDL_TrayMenu *menu, int pos, const char *label, SDL_TrayEntryFlags flags) { return 0; }
bool SDL_IsAudioDevicePhysical(SDL_AudioDeviceID devid) { return 0; }
bool SDL_IsAudioDevicePlayback(SDL_AudioDeviceID devid) { return 0; }
bool SDL_IsGamepad(SDL_JoystickID instance_id) { return 0; }
bool SDL_IsJoystickHaptic(SDL_Joystick *joystick) { return 0; }
bool SDL_IsJoystickVirtual(SDL_JoystickID instance_id) { return 0; }
bool SDL_IsMainThread(void) { return 0; }
bool SDL_IsMouseHaptic(void) { return 0; }
bool SDL_IsTV(void) { return 0; }
bool SDL_IsTablet(void) { return 0; }
bool SDL_JoystickConnected(SDL_Joystick *joystick) { return 0; }
bool SDL_JoystickEventsEnabled(void) { return 0; }
SDL_Surface * SDL_LoadBMP(const char *file) { return 0; }
SDL_Surface * SDL_LoadBMP_IO(SDL_IOStream *src, bool closeio) { return 0; }
void * SDL_LoadFile(const char *file, size_t *datasize) { return 0; }
bool SDL_LoadFileAsync(const char *file, SDL_AsyncIOQueue *queue, void *userdata) { return 0; }
void * SDL_LoadFile_IO(SDL_IOStream *src, size_t *datasize, bool closeio) { return 0; }
SDL_FunctionPointer SDL_LoadFunction(SDL_SharedObject *handle, const char *name) { return 0; }
SDL_SharedObject * SDL_LoadObject(const char *sofile) { return 0; }
SDL_Surface * SDL_LoadPNG(const char *file) { return 0; }
SDL_Surface * SDL_LoadPNG_IO(SDL_IOStream *src, bool closeio) { return 0; }
SDL_Surface * SDL_LoadSurface(const char *file) { return 0; }
SDL_Surface * SDL_LoadSurface_IO(SDL_IOStream *src, bool closeio) { return 0; }
bool SDL_LoadWAV(const char *path, SDL_AudioSpec *spec, Uint8 **audio_buf, Uint32 *audio_len) { return 0; }
bool SDL_LoadWAV_IO(SDL_IOStream *src, bool closeio, SDL_AudioSpec *spec, Uint8 **audio_buf, Uint32 *audio_len) { return 0; }
bool SDL_LockAudioStream(SDL_AudioStream *stream) { return 0; }
void SDL_LockJoysticks(void) SDL_ACQUIRE(SDL_joystick_lock) { (void)0; }
bool SDL_LockProperties(SDL_PropertiesID props) { return 0; }
bool SDL_LockSurface(SDL_Surface *surface) { return 0; }
bool SDL_LockTexture(SDL_Texture *texture, const SDL_Rect *rect, void **pixels, int *pitch) { return 0; }
bool SDL_LockTextureToSurface(SDL_Texture *texture, const SDL_Rect *rect, SDL_Surface **surface) { return 0; }
void SDL_Log(SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1) { (void)0; }
void SDL_LogCritical(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogDebug(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogError(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogInfo(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogMessage(int category, SDL_LogPriority priority, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(3) { (void)0; }
void SDL_LogMessageV(int category, SDL_LogPriority priority, SDL_PRINTF_FORMAT_STRING const char *fmt, va_list ap) SDL_PRINTF_VARARG_FUNCV(3) { (void)0; }
void SDL_LogTrace(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogVerbose(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void SDL_LogWarn(int category, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2) { (void)0; }
void * SDL_MapGPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer, bool cycle) { return 0; }
Uint32 SDL_MapRGB(const SDL_PixelFormatDetails *format, const SDL_Palette *palette, Uint8 r, Uint8 g, Uint8 b) { return 0; }
Uint32 SDL_MapRGBA(const SDL_PixelFormatDetails *format, const SDL_Palette *palette, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return 0; }
Uint32 SDL_MapSurfaceRGB(SDL_Surface *surface, Uint8 r, Uint8 g, Uint8 b) { return 0; }
Uint32 SDL_MapSurfaceRGBA(SDL_Surface *surface, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return 0; }
bool SDL_MaximizeWindow(SDL_Window *window) { return 0; }
SDL_MetalView SDL_Metal_CreateView(SDL_Window *window) { return 0; }
void SDL_Metal_DestroyView(SDL_MetalView view) { (void)0; }
void * SDL_Metal_GetLayer(SDL_MetalView view) { return 0; }
bool SDL_MinimizeWindow(SDL_Window *window) { return 0; }
bool SDL_MixAudio(Uint8 *dst, const Uint8 *src, SDL_AudioFormat format, Uint32 len, float volume) { return 0; }
SDL_AudioDeviceID SDL_OpenAudioDevice(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec) { return 0; }
SDL_AudioStream * SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec, SDL_AudioStreamCallback callback, void *userdata) { return 0; }
SDL_Camera * SDL_OpenCamera(SDL_CameraID instance_id, const SDL_CameraSpec *spec) { return 0; }
SDL_Storage * SDL_OpenFileStorage(const char *path) { return 0; }
SDL_Gamepad * SDL_OpenGamepad(SDL_JoystickID instance_id) { return 0; }
SDL_Haptic * SDL_OpenHaptic(SDL_HapticID instance_id) { return 0; }
SDL_Haptic * SDL_OpenHapticFromJoystick(SDL_Joystick *joystick) { return 0; }
SDL_Haptic * SDL_OpenHapticFromMouse(void) { return 0; }
SDL_IOStream * SDL_OpenIO(const SDL_IOStreamInterface *iface, void *userdata) { return 0; }
SDL_Joystick * SDL_OpenJoystick(SDL_JoystickID instance_id) { return 0; }
SDL_Sensor * SDL_OpenSensor(SDL_SensorID instance_id) { return 0; }
SDL_Storage * SDL_OpenStorage(const SDL_StorageInterface *iface, void *userdata) { return 0; }
SDL_Storage * SDL_OpenTitleStorage(const char *override, SDL_PropertiesID props) { return 0; }
SDL_Storage * SDL_OpenUserStorage(const char *org, const char *app, SDL_PropertiesID props) { return 0; }
bool SDL_OutOfMemory(void) { return 0; }
bool SDL_PauseAudioDevice(SDL_AudioDeviceID devid) { return 0; }
bool SDL_PauseAudioStreamDevice(SDL_AudioStream *stream) { return 0; }
bool SDL_PauseHaptic(SDL_Haptic *haptic) { return 0; }
int SDL_PeepEvents(SDL_Event *events, int numevents, SDL_EventAction action, Uint32 minType, Uint32 maxType) { return 0; }
bool SDL_PlayHapticRumble(SDL_Haptic *haptic, float strength, Uint32 length) { return 0; }
void SDL_PopGPUDebugGroup(SDL_GPUCommandBuffer *command_buffer) { (void)0; }
bool SDL_PremultiplyAlpha(int width, int height, SDL_PixelFormat src_format, const void *src, int src_pitch, SDL_PixelFormat dst_format, void *dst, int dst_pitch, bool linear) { return 0; }
bool SDL_PremultiplySurfaceAlpha(SDL_Surface *surface, bool linear) { return 0; }
bool SDL_PushEvent(SDL_Event *event) { return 0; }
void SDL_PushGPUComputeUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length) { (void)0; }
void SDL_PushGPUDebugGroup(SDL_GPUCommandBuffer *command_buffer, const char *name) { (void)0; }
void SDL_PushGPUFragmentUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length) { (void)0; }
void SDL_PushGPUVertexUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length) { (void)0; }
bool SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len) { return 0; }
bool SDL_PutAudioStreamDataNoCopy(SDL_AudioStream *stream, const void *buf, int len, SDL_AudioStreamDataCompleteCallback callback, void *userdata) { return 0; }
bool SDL_PutAudioStreamPlanarData(SDL_AudioStream *stream, const void * const *channel_buffers, int num_channels, int num_samples) { return 0; }
bool SDL_QueryGPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) { return 0; }
void SDL_QuitSubSystem(SDL_InitFlags flags) { (void)0; }
bool SDL_RaiseWindow(SDL_Window *window) { return 0; }
bool SDL_ReadAsyncIO(SDL_AsyncIO *asyncio, void *ptr, Uint64 offset, Uint64 size, SDL_AsyncIOQueue *queue, void *userdata) { return 0; }
size_t SDL_ReadIO(SDL_IOStream *context, void *ptr, size_t size) { return 0; }
bool SDL_ReadS16BE(SDL_IOStream *src, Sint16 *value) { return 0; }
bool SDL_ReadS16LE(SDL_IOStream *src, Sint16 *value) { return 0; }
bool SDL_ReadS32BE(SDL_IOStream *src, Sint32 *value) { return 0; }
bool SDL_ReadS32LE(SDL_IOStream *src, Sint32 *value) { return 0; }
bool SDL_ReadS64BE(SDL_IOStream *src, Sint64 *value) { return 0; }
bool SDL_ReadS64LE(SDL_IOStream *src, Sint64 *value) { return 0; }
bool SDL_ReadS8(SDL_IOStream *src, Sint8 *value) { return 0; }
bool SDL_ReadStorageFile(SDL_Storage *storage, const char *path, void *destination, Uint64 length) { return 0; }
bool SDL_ReadSurfacePixel(SDL_Surface *surface, int x, int y, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a) { return 0; }
bool SDL_ReadSurfacePixelFloat(SDL_Surface *surface, int x, int y, float *r, float *g, float *b, float *a) { return 0; }
bool SDL_ReadU16BE(SDL_IOStream *src, Uint16 *value) { return 0; }
bool SDL_ReadU16LE(SDL_IOStream *src, Uint16 *value) { return 0; }
bool SDL_ReadU32BE(SDL_IOStream *src, Uint32 *value) { return 0; }
bool SDL_ReadU32LE(SDL_IOStream *src, Uint32 *value) { return 0; }
bool SDL_ReadU64BE(SDL_IOStream *src, Uint64 *value) { return 0; }
bool SDL_ReadU64LE(SDL_IOStream *src, Uint64 *value) { return 0; }
bool SDL_ReadU8(SDL_IOStream *src, Uint8 *value) { return 0; }
Uint32 SDL_RegisterEvents(int numevents) { return 0; }
void SDL_ReleaseCameraFrame(SDL_Camera *camera, SDL_Surface *frame) { (void)0; }
void SDL_ReleaseGPUBuffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer) { (void)0; }
void SDL_ReleaseGPUComputePipeline(SDL_GPUDevice *device, SDL_GPUComputePipeline *compute_pipeline) { (void)0; }
void SDL_ReleaseGPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) { (void)0; }
void SDL_ReleaseGPUGraphicsPipeline(SDL_GPUDevice *device, SDL_GPUGraphicsPipeline *graphics_pipeline) { (void)0; }
void SDL_ReleaseGPUSampler(SDL_GPUDevice *device, SDL_GPUSampler *sampler) { (void)0; }
void SDL_ReleaseGPUShader(SDL_GPUDevice *device, SDL_GPUShader *shader) { (void)0; }
void SDL_ReleaseGPUTexture(SDL_GPUDevice *device, SDL_GPUTexture *texture) { (void)0; }
void SDL_ReleaseGPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer) { (void)0; }
void SDL_ReleaseWindowFromGPUDevice(SDL_GPUDevice *device, SDL_Window *window) { (void)0; }
bool SDL_ReloadGamepadMappings(void) { return 0; }
void SDL_RemoveEventWatch(SDL_EventFilter filter, void *userdata) { (void)0; }
void SDL_RemoveHintCallback(const char *name, SDL_HintCallback callback, void *userdata) { (void)0; }
bool SDL_RemovePath(const char *path) { return 0; }
bool SDL_RemoveStoragePath(SDL_Storage *storage, const char *path) { return 0; }
void SDL_RemoveSurfaceAlternateImages(SDL_Surface *surface) { (void)0; }
bool SDL_RemoveTimer(SDL_TimerID id) { return 0; }
void SDL_RemoveTrayEntry(SDL_TrayEntry *entry) { (void)0; }
bool SDL_RenamePath(const char *oldpath, const char *newpath) { return 0; }
bool SDL_RenameStoragePath(SDL_Storage *storage, const char *oldpath, const char *newpath) { return 0; }
bool SDL_RenderClear(SDL_Renderer *renderer) { return 0; }
bool SDL_RenderClipEnabled(SDL_Renderer *renderer) { return 0; }
bool SDL_RenderCoordinatesFromWindow(SDL_Renderer *renderer, float window_x, float window_y, float *x, float *y) { return 0; }
bool SDL_RenderCoordinatesToWindow(SDL_Renderer *renderer, float x, float y, float *window_x, float *window_y) { return 0; }
bool SDL_RenderDebugText(SDL_Renderer *renderer, float x, float y, const char *str) { return 0; }
bool SDL_RenderDebugTextFormat(SDL_Renderer *renderer, float x, float y, SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(4) { return 0; }
bool SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_FRect *rect) { return 0; }
bool SDL_RenderFillRects(SDL_Renderer *renderer, const SDL_FRect *rects, int count) { return 0; }
bool SDL_RenderGeometry(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Vertex *vertices, int num_vertices, const int *indices, int num_indices) { return 0; }
bool SDL_RenderGeometryRaw(SDL_Renderer *renderer, SDL_Texture *texture, const float *xy, int xy_stride, const SDL_FColor *color, int color_stride, const float *uv, int uv_stride, int num_vertices, const void *indices, int num_indices, int size_indices) { return 0; }
bool SDL_RenderLine(SDL_Renderer *renderer, float x1, float y1, float x2, float y2) { return 0; }
bool SDL_RenderLines(SDL_Renderer *renderer, const SDL_FPoint *points, int count) { return 0; }
bool SDL_RenderPoint(SDL_Renderer *renderer, float x, float y) { return 0; }
bool SDL_RenderPoints(SDL_Renderer *renderer, const SDL_FPoint *points, int count) { return 0; }
bool SDL_RenderPresent(SDL_Renderer *renderer) { return 0; }
SDL_Surface * SDL_RenderReadPixels(SDL_Renderer *renderer, const SDL_Rect *rect) { return 0; }
bool SDL_RenderRect(SDL_Renderer *renderer, const SDL_FRect *rect) { return 0; }
bool SDL_RenderRects(SDL_Renderer *renderer, const SDL_FRect *rects, int count) { return 0; }
bool SDL_RenderTexture(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, const SDL_FRect *dstrect) { return 0; }
bool SDL_RenderTexture9Grid(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, float left_width, float right_width, float top_height, float bottom_height, float scale, const SDL_FRect *dstrect) { return 0; }
bool SDL_RenderTexture9GridTiled(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, float left_width, float right_width, float top_height, float bottom_height, float scale, const SDL_FRect *dstrect, float tileScale) { return 0; }
bool SDL_RenderTextureAffine(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, const SDL_FPoint *origin, const SDL_FPoint *right, const SDL_FPoint *down) { return 0; }
bool SDL_RenderTextureRotated(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, const SDL_FRect *dstrect, double angle, const SDL_FPoint *center, SDL_FlipMode flip) { return 0; }
bool SDL_RenderTextureTiled(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_FRect *srcrect, float scale, const SDL_FRect *dstrect) { return 0; }
bool SDL_RenderViewportSet(SDL_Renderer *renderer) { return 0; }
bool SDL_ResetHint(const char *name) { return 0; }
void SDL_ResetHints(void) { (void)0; }
void SDL_ResetKeyboard(void) { (void)0; }
void SDL_ResetLogPriorities(void) { (void)0; }
bool SDL_ResumeAudioDevice(SDL_AudioDeviceID devid) { return 0; }
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream) { return 0; }
bool SDL_ResumeHaptic(SDL_Haptic *haptic) { return 0; }
SDL_Surface * SDL_RotateSurface(SDL_Surface *surface, float angle) { return 0; }
bool SDL_RumbleGamepad(SDL_Gamepad *gamepad, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble, Uint32 duration_ms) { return 0; }
bool SDL_RumbleGamepadTriggers(SDL_Gamepad *gamepad, Uint16 left_rumble, Uint16 right_rumble, Uint32 duration_ms) { return 0; }
bool SDL_RumbleJoystick(SDL_Joystick *joystick, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble, Uint32 duration_ms) { return 0; }
bool SDL_RumbleJoystickTriggers(SDL_Joystick *joystick, Uint16 left_rumble, Uint16 right_rumble, Uint32 duration_ms) { return 0; }
int SDL_RunApp(int argc, char *argv[], SDL_main_func mainFunction, void *reserved) { return 0; }
bool SDL_RunHapticEffect(SDL_Haptic *haptic, SDL_HapticEffectID effect, Uint32 iterations) { return 0; }
bool SDL_RunOnMainThread(SDL_MainThreadCallback callback, void *userdata, bool wait_complete) { return 0; }
bool SDL_SaveBMP(SDL_Surface *surface, const char *file) { return 0; }
bool SDL_SaveBMP_IO(SDL_Surface *surface, SDL_IOStream *dst, bool closeio) { return 0; }
bool SDL_SaveFile(const char *file, const void *data, size_t datasize) { return 0; }
bool SDL_SaveFile_IO(SDL_IOStream *src, const void *data, size_t datasize, bool closeio) { return 0; }
bool SDL_SavePNG(SDL_Surface *surface, const char *file) { return 0; }
bool SDL_SavePNG_IO(SDL_Surface *surface, SDL_IOStream *dst, bool closeio) { return 0; }
SDL_Surface * SDL_ScaleSurface(SDL_Surface *surface, int width, int height, SDL_ScaleMode scaleMode) { return 0; }
bool SDL_ScreenSaverEnabled(void) { return 0; }
Sint64 SDL_SeekIO(SDL_IOStream *context, Sint64 offset, SDL_IOWhence whence) { return 0; }
bool SDL_SendGamepadEffect(SDL_Gamepad *gamepad, const void *data, int size) { return 0; }
bool SDL_SendJoystickEffect(SDL_Joystick *joystick, const void *data, int size) { return 0; }
bool SDL_SendJoystickVirtualSensorData(SDL_Joystick *joystick, SDL_SensorType type, Uint64 sensor_timestamp, const float *data, int num_values) { return 0; }
bool SDL_SetAppMetadata(const char *appname, const char *appversion, const char *appidentifier) { return 0; }
bool SDL_SetAudioDeviceGain(SDL_AudioDeviceID devid, float gain) { return 0; }
bool SDL_SetAudioPostmixCallback(SDL_AudioDeviceID devid, SDL_AudioPostmixCallback callback, void *userdata) { return 0; }
bool SDL_SetAudioStreamFormat(SDL_AudioStream *stream, const SDL_AudioSpec *src_spec, const SDL_AudioSpec *dst_spec) { return 0; }
bool SDL_SetAudioStreamFrequencyRatio(SDL_AudioStream *stream, float ratio) { return 0; }
bool SDL_SetAudioStreamGain(SDL_AudioStream *stream, float gain) { return 0; }
bool SDL_SetAudioStreamGetCallback(SDL_AudioStream *stream, SDL_AudioStreamCallback callback, void *userdata) { return 0; }
bool SDL_SetAudioStreamInputChannelMap(SDL_AudioStream *stream, const int *chmap, int count) { return 0; }
bool SDL_SetAudioStreamOutputChannelMap(SDL_AudioStream *stream, const int *chmap, int count) { return 0; }
bool SDL_SetAudioStreamPutCallback(SDL_AudioStream *stream, SDL_AudioStreamCallback callback, void *userdata) { return 0; }
bool SDL_SetBooleanProperty(SDL_PropertiesID props, const char *name, bool value) { return 0; }
bool SDL_SetClipboardData(SDL_ClipboardDataCallback callback, SDL_ClipboardCleanupCallback cleanup, void *userdata, const char *const *mime_types, size_t num_mime_types) { return 0; }
bool SDL_SetDefaultTextureScaleMode(SDL_Renderer *renderer, SDL_ScaleMode scale_mode) { return 0; }
bool SDL_SetEnvironmentVariable(SDL_Environment *env, const char *name, const char *value, bool overwrite) { return 0; }
bool SDL_SetError(SDL_PRINTF_FORMAT_STRING const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(1) { return 0; }
bool SDL_SetErrorV(SDL_PRINTF_FORMAT_STRING const char *fmt, va_list ap) SDL_PRINTF_VARARG_FUNCV(1) { return 0; }
void SDL_SetEventEnabled(Uint32 type, bool enabled) { (void)0; }
void SDL_SetEventFilter(SDL_EventFilter filter, void *userdata) { (void)0; }
bool SDL_SetFloatProperty(SDL_PropertiesID props, const char *name, float value) { return 0; }
bool SDL_SetGPUAllowedFramesInFlight(SDL_GPUDevice *device, Uint32 allowed_frames_in_flight) { return 0; }
void SDL_SetGPUBlendConstants(SDL_GPURenderPass *render_pass, SDL_FColor blend_constants) { (void)0; }
void SDL_SetGPUBufferName(SDL_GPUDevice *device, SDL_GPUBuffer *buffer, const char *text) { (void)0; }
bool SDL_SetGPURenderState(SDL_Renderer *renderer, SDL_GPURenderState *state) { return 0; }
bool SDL_SetGPURenderStateFragmentUniforms(SDL_GPURenderState *state, Uint32 slot_index, const void *data, Uint32 length) { return 0; }
void SDL_SetGPUScissor(SDL_GPURenderPass *render_pass, const SDL_Rect *scissor) { (void)0; }
void SDL_SetGPUStencilReference(SDL_GPURenderPass *render_pass, Uint8 reference) { (void)0; }
bool SDL_SetGPUSwapchainParameters(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition swapchain_composition, SDL_GPUPresentMode present_mode) { return 0; }
void SDL_SetGPUTextureName(SDL_GPUDevice *device, SDL_GPUTexture *texture, const char *text) { (void)0; }
void SDL_SetGPUViewport(SDL_GPURenderPass *render_pass, const SDL_GPUViewport *viewport) { (void)0; }
void SDL_SetGamepadEventsEnabled(bool enabled) { (void)0; }
bool SDL_SetGamepadLED(SDL_Gamepad *gamepad, Uint8 red, Uint8 green, Uint8 blue) { return 0; }
bool SDL_SetGamepadMapping(SDL_JoystickID instance_id, const char *mapping) { return 0; }
bool SDL_SetGamepadPlayerIndex(SDL_Gamepad *gamepad, int player_index) { return 0; }
bool SDL_SetGamepadSensorEnabled(SDL_Gamepad *gamepad, SDL_SensorType type, bool enabled) { return 0; }
bool SDL_SetHapticAutocenter(SDL_Haptic *haptic, int autocenter) { return 0; }
bool SDL_SetHapticGain(SDL_Haptic *haptic, int gain) { return 0; }
bool SDL_SetHintWithPriority(const char *name, const char *value, SDL_HintPriority priority) { return 0; }
void SDL_SetJoystickEventsEnabled(bool enabled) { (void)0; }
bool SDL_SetJoystickLED(SDL_Joystick *joystick, Uint8 red, Uint8 green, Uint8 blue) { return 0; }
bool SDL_SetJoystickPlayerIndex(SDL_Joystick *joystick, int player_index) { return 0; }
bool SDL_SetJoystickVirtualAxis(SDL_Joystick *joystick, int axis, Sint16 value) { return 0; }
bool SDL_SetJoystickVirtualBall(SDL_Joystick *joystick, int ball, Sint16 xrel, Sint16 yrel) { return 0; }
bool SDL_SetJoystickVirtualButton(SDL_Joystick *joystick, int button, bool down) { return 0; }
bool SDL_SetJoystickVirtualHat(SDL_Joystick *joystick, int hat, Uint8 value) { return 0; }
bool SDL_SetJoystickVirtualTouchpad(SDL_Joystick *joystick, int touchpad, int finger, bool down, float x, float y, float pressure) { return 0; }
void SDL_SetLogPriority(int category, SDL_LogPriority priority) { (void)0; }
bool SDL_SetLogPriorityPrefix(SDL_LogPriority priority, const char *prefix) { return 0; }
void SDL_SetMainReady(void) { (void)0; }
bool SDL_SetMemoryFunctions(SDL_malloc_func malloc_func, SDL_calloc_func calloc_func, SDL_realloc_func realloc_func, SDL_free_func free_func) { return 0; }
void SDL_SetModState(SDL_Keymod modstate) { (void)0; }
bool SDL_SetNumberProperty(SDL_PropertiesID props, const char *name, Sint64 value) { return 0; }
bool SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors, int firstcolor, int ncolors) { return 0; }
bool SDL_SetPointerProperty(SDL_PropertiesID props, const char *name, void *value) { return 0; }
bool SDL_SetPointerPropertyWithCleanup(SDL_PropertiesID props, const char *name, void *value, SDL_CleanupPropertyCallback cleanup, void *userdata) { return 0; }
bool SDL_SetPrimarySelectionText(const char *text) { return 0; }
bool SDL_SetRelativeMouseTransform(SDL_MouseMotionTransformCallback callback, void *userdata) { return 0; }
bool SDL_SetRenderClipRect(SDL_Renderer *renderer, const SDL_Rect *rect) { return 0; }
bool SDL_SetRenderColorScale(SDL_Renderer *renderer, float scale) { return 0; }
bool SDL_SetRenderDrawBlendMode(SDL_Renderer *renderer, SDL_BlendMode blendMode) { return 0; }
bool SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return 0; }
bool SDL_SetRenderDrawColorFloat(SDL_Renderer *renderer, float r, float g, float b, float a) { return 0; }
bool SDL_SetRenderLogicalPresentation(SDL_Renderer *renderer, int w, int h, SDL_RendererLogicalPresentation mode) { return 0; }
bool SDL_SetRenderScale(SDL_Renderer *renderer, float scaleX, float scaleY) { return 0; }
bool SDL_SetRenderTarget(SDL_Renderer *renderer, SDL_Texture *texture) { return 0; }
bool SDL_SetRenderTextureAddressMode(SDL_Renderer *renderer, SDL_TextureAddressMode u_mode, SDL_TextureAddressMode v_mode) { return 0; }
bool SDL_SetRenderVSync(SDL_Renderer *renderer, int vsync) { return 0; }
bool SDL_SetRenderViewport(SDL_Renderer *renderer, const SDL_Rect *rect) { return 0; }
bool SDL_SetScancodeName(SDL_Scancode scancode, const char *name) { return 0; }
bool SDL_SetStringProperty(SDL_PropertiesID props, const char *name, const char *value) { return 0; }
bool SDL_SetSurfaceAlphaMod(SDL_Surface *surface, Uint8 alpha) { return 0; }
bool SDL_SetSurfaceBlendMode(SDL_Surface *surface, SDL_BlendMode blendMode) { return 0; }
bool SDL_SetSurfaceClipRect(SDL_Surface *surface, const SDL_Rect *rect) { return 0; }
bool SDL_SetSurfaceColorKey(SDL_Surface *surface, bool enabled, Uint32 key) { return 0; }
bool SDL_SetSurfaceColorMod(SDL_Surface *surface, Uint8 r, Uint8 g, Uint8 b) { return 0; }
bool SDL_SetSurfaceColorspace(SDL_Surface *surface, SDL_Colorspace colorspace) { return 0; }
bool SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette) { return 0; }
bool SDL_SetSurfaceRLE(SDL_Surface *surface, bool enabled) { return 0; }
bool SDL_SetTLS(SDL_TLSID *id, const void *value, SDL_TLSDestructorCallback destructor) { return 0; }
bool SDL_SetTextureAlphaMod(SDL_Texture *texture, Uint8 alpha) { return 0; }
bool SDL_SetTextureAlphaModFloat(SDL_Texture *texture, float alpha) { return 0; }
bool SDL_SetTextureBlendMode(SDL_Texture *texture, SDL_BlendMode blendMode) { return 0; }
bool SDL_SetTextureColorMod(SDL_Texture *texture, Uint8 r, Uint8 g, Uint8 b) { return 0; }
bool SDL_SetTextureColorModFloat(SDL_Texture *texture, float r, float g, float b) { return 0; }
bool SDL_SetTexturePalette(SDL_Texture *texture, SDL_Palette *palette) { return 0; }
bool SDL_SetTextureScaleMode(SDL_Texture *texture, SDL_ScaleMode scaleMode) { return 0; }
void SDL_SetTrayEntryCallback(SDL_TrayEntry *entry, SDL_TrayCallback callback, void *userdata) { (void)0; }
void SDL_SetTrayEntryChecked(SDL_TrayEntry *entry, bool checked) { (void)0; }
void SDL_SetTrayEntryEnabled(SDL_TrayEntry *entry, bool enabled) { (void)0; }
void SDL_SetTrayEntryLabel(SDL_TrayEntry *entry, const char *label) { (void)0; }
void SDL_SetTrayIcon(SDL_Tray *tray, SDL_Surface *icon) { (void)0; }
void SDL_SetTrayTooltip(SDL_Tray *tray, const char *tooltip) { (void)0; }
bool SDL_SetWindowAlwaysOnTop(SDL_Window *window, bool on_top) { return 0; }
bool SDL_SetWindowAspectRatio(SDL_Window *window, float min_aspect, float max_aspect) { return 0; }
bool SDL_SetWindowFillDocument(SDL_Window *window, bool fill) { return 0; }
bool SDL_SetWindowFocusable(SDL_Window *window, bool focusable) { return 0; }
bool SDL_SetWindowHitTest(SDL_Window *window, SDL_HitTest callback, void *callback_data) { return 0; }
bool SDL_SetWindowKeyboardGrab(SDL_Window *window, bool grabbed) { return 0; }
bool SDL_SetWindowModal(SDL_Window *window, bool modal) { return 0; }
bool SDL_SetWindowMouseRect(SDL_Window *window, const SDL_Rect *rect) { return 0; }
bool SDL_SetWindowOpacity(SDL_Window *window, float opacity) { return 0; }
bool SDL_SetWindowParent(SDL_Window *window, SDL_Window *parent) { return 0; }
bool SDL_SetWindowProgressState(SDL_Window *window, SDL_ProgressState state) { return 0; }
bool SDL_SetWindowProgressValue(SDL_Window *window, float value) { return 0; }
bool SDL_SetWindowResizable(SDL_Window *window, bool resizable) { return 0; }
bool SDL_SetWindowShape(SDL_Window *window, SDL_Surface *shape) { return 0; }
bool SDL_SetWindowSurfaceVSync(SDL_Window *window, int vsync) { return 0; }
void SDL_ShowFileDialogWithProperties(SDL_FileDialogType type, SDL_DialogFileCallback callback, void *userdata, SDL_PropertiesID props) { (void)0; }
void SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const SDL_DialogFileFilter *filters, int nfilters, const char *default_location, bool allow_many) { (void)0; }
void SDL_ShowOpenFolderDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const char *default_location, bool allow_many) { (void)0; }
void SDL_ShowSaveFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const SDL_DialogFileFilter *filters, int nfilters, const char *default_location) { (void)0; }
bool SDL_ShowWindowSystemMenu(SDL_Window *window, int x, int y) { return 0; }
void SDL_SignalAsyncIOQueue(SDL_AsyncIOQueue *queue) { (void)0; }
bool SDL_StopHapticEffect(SDL_Haptic *haptic, SDL_HapticEffectID effect) { return 0; }
bool SDL_StopHapticEffects(SDL_Haptic *haptic) { return 0; }
bool SDL_StopHapticRumble(SDL_Haptic *haptic) { return 0; }
bool SDL_StorageReady(SDL_Storage *storage) { return 0; }
bool SDL_StretchSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect, SDL_ScaleMode scaleMode) { return 0; }
SDL_GUID SDL_StringToGUID(const char *pchGUID) { SDL_GUID r; memset(&r, 0, sizeof r); return r; }
bool SDL_SubmitGPUCommandBuffer(SDL_GPUCommandBuffer *command_buffer) { return 0; }
SDL_GPUFence * SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer *command_buffer) { return 0; }
bool SDL_SurfaceHasAlternateImages(SDL_Surface *surface) { return 0; }
bool SDL_SurfaceHasColorKey(SDL_Surface *surface) { return 0; }
bool SDL_SurfaceHasRLE(SDL_Surface *surface) { return 0; }
Sint64 SDL_TellIO(SDL_IOStream *context) { return 0; }
SDL_Time SDL_TimeFromWindows(Uint32 dwLowDateTime, Uint32 dwHighDateTime) { return 0; }
bool SDL_TimeToDateTime(SDL_Time ticks, SDL_DateTime *dt, bool localTime) { return 0; }
void SDL_TimeToWindows(SDL_Time ticks, Uint32 *dwLowDateTime, Uint32 *dwHighDateTime) { (void)0; }
void SDL_UnbindAudioStream(SDL_AudioStream *stream) { (void)0; }
void SDL_UnbindAudioStreams(SDL_AudioStream * const *streams, int num_streams) { (void)0; }
void SDL_UnloadObject(SDL_SharedObject *handle) { (void)0; }
bool SDL_UnlockAudioStream(SDL_AudioStream *stream) { return 0; }
void SDL_UnlockJoysticks(void) SDL_RELEASE(SDL_joystick_lock) { (void)0; }
void SDL_UnlockProperties(SDL_PropertiesID props) { (void)0; }
void SDL_UnlockSurface(SDL_Surface *surface) { (void)0; }
void SDL_UnlockTexture(SDL_Texture *texture) { (void)0; }
void SDL_UnmapGPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer) { (void)0; }
bool SDL_UnsetEnvironmentVariable(SDL_Environment *env, const char *name) { return 0; }
void SDL_UpdateGamepads(void) { (void)0; }
bool SDL_UpdateHapticEffect(SDL_Haptic *haptic, SDL_HapticEffectID effect, const SDL_HapticEffect *data) { return 0; }
void SDL_UpdateJoysticks(void) { (void)0; }
bool SDL_UpdateNVTexture(SDL_Texture *texture, const SDL_Rect *rect, const Uint8 *Yplane, int Ypitch, const Uint8 *UVplane, int UVpitch) { return 0; }
void SDL_UpdateSensors(void) { (void)0; }
bool SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch) { return 0; }
void SDL_UpdateTrays(void) { (void)0; }
bool SDL_UpdateWindowSurface(SDL_Window *window) { return 0; }
bool SDL_UpdateWindowSurfaceRects(SDL_Window *window, const SDL_Rect *rects, int numrects) { return 0; }
bool SDL_UpdateYUVTexture(SDL_Texture *texture, const SDL_Rect *rect, const Uint8 *Yplane, int Ypitch, const Uint8 *Uplane, int Upitch, const Uint8 *Vplane, int Vpitch) { return 0; }
void SDL_UploadToGPUBuffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUTransferBufferLocation *source, const SDL_GPUBufferRegion *destination, bool cycle) { (void)0; }
void SDL_UploadToGPUTexture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureTransferInfo *source, const SDL_GPUTextureRegion *destination, bool cycle) { (void)0; }
void SDL_Vulkan_DestroySurface(VkInstance instance, VkSurfaceKHR surface, const struct VkAllocationCallbacks *allocator) { (void)0; }
bool SDL_WaitAndAcquireGPUSwapchainTexture(SDL_GPUCommandBuffer *command_buffer, SDL_Window *window, SDL_GPUTexture **swapchain_texture, Uint32 *swapchain_texture_width, Uint32 *swapchain_texture_height) { return 0; }
bool SDL_WaitAsyncIOResult(SDL_AsyncIOQueue *queue, SDL_AsyncIOOutcome *outcome, Sint32 timeoutMS) { return 0; }
bool SDL_WaitEvent(SDL_Event *event) { return 0; }
bool SDL_WaitEventTimeout(SDL_Event *event, Sint32 timeoutMS) { return 0; }
bool SDL_WaitForGPUFences(SDL_GPUDevice *device, bool wait_all, SDL_GPUFence *const *fences, Uint32 num_fences) { return 0; }
bool SDL_WaitForGPUIdle(SDL_GPUDevice *device) { return 0; }
bool SDL_WaitForGPUSwapchain(SDL_GPUDevice *device, SDL_Window *window) { return 0; }
bool SDL_WarpMouseGlobal(float x, float y) { return 0; }
SDL_InitFlags SDL_WasInit(SDL_InitFlags flags) { return 0; }
bool SDL_WindowHasSurface(SDL_Window *window) { return 0; }
bool SDL_WindowSupportsGPUPresentMode(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUPresentMode present_mode) { return 0; }
bool SDL_WindowSupportsGPUSwapchainComposition(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition swapchain_composition) { return 0; }
bool SDL_WriteAsyncIO(SDL_AsyncIO *asyncio, void *ptr, Uint64 offset, Uint64 size, SDL_AsyncIOQueue *queue, void *userdata) { return 0; }
size_t SDL_WriteIO(SDL_IOStream *context, const void *ptr, size_t size) { return 0; }
bool SDL_WriteS16BE(SDL_IOStream *dst, Sint16 value) { return 0; }
bool SDL_WriteS16LE(SDL_IOStream *dst, Sint16 value) { return 0; }
bool SDL_WriteS32BE(SDL_IOStream *dst, Sint32 value) { return 0; }
bool SDL_WriteS32LE(SDL_IOStream *dst, Sint32 value) { return 0; }
bool SDL_WriteS64BE(SDL_IOStream *dst, Sint64 value) { return 0; }
bool SDL_WriteS64LE(SDL_IOStream *dst, Sint64 value) { return 0; }
bool SDL_WriteS8(SDL_IOStream *dst, Sint8 value) { return 0; }
bool SDL_WriteStorageFile(SDL_Storage *storage, const char *path, const void *source, Uint64 length) { return 0; }
bool SDL_WriteSurfacePixel(SDL_Surface *surface, int x, int y, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return 0; }
bool SDL_WriteSurfacePixelFloat(SDL_Surface *surface, int x, int y, float r, float g, float b, float a) { return 0; }
bool SDL_WriteU16BE(SDL_IOStream *dst, Uint16 value) { return 0; }
bool SDL_WriteU16LE(SDL_IOStream *dst, Uint16 value) { return 0; }
bool SDL_WriteU32BE(SDL_IOStream *dst, Uint32 value) { return 0; }
bool SDL_WriteU32LE(SDL_IOStream *dst, Uint32 value) { return 0; }
bool SDL_WriteU64BE(SDL_IOStream *dst, Uint64 value) { return 0; }
bool SDL_WriteU64LE(SDL_IOStream *dst, Uint64 value) { return 0; }
bool SDL_WriteU8(SDL_IOStream *dst, Uint8 value) { return 0; }
void * SDL_aligned_alloc(size_t alignment, size_t size) { return 0; }
void SDL_aligned_free(void *mem) { (void)0; }
void * SDL_bsearch(const void *key, const void *base, size_t nmemb, size_t size, SDL_CompareCallback compare) { return 0; }
void * SDL_bsearch_r(const void *key, const void *base, size_t nmemb, size_t size, SDL_CompareCallback_r compare, void *userdata) { return 0; }
void * SDL_calloc(size_t nmemb, size_t size) { return 0; }
Uint16 SDL_crc16(Uint16 crc, const void *data, size_t len) { return 0; }
Uint32 SDL_crc32(Uint32 crc, const void *data, size_t len) { return 0; }
const char * SDL_getenv(const char *name) { return 0; }
const char * SDL_getenv_unsafe(const char *name) { return 0; }
void SDL_hid_ble_scan(bool active) { (void)0; }
int SDL_hid_close(SDL_hid_device *dev) { return 0; }
Uint32 SDL_hid_device_change_count(void) { return 0; }
SDL_hid_device_info * SDL_hid_enumerate(unsigned short vendor_id, unsigned short product_id) { return 0; }
int SDL_hid_exit(void) { return 0; }
void SDL_hid_free_enumeration(SDL_hid_device_info *devs) { (void)0; }
SDL_hid_device_info * SDL_hid_get_device_info(SDL_hid_device *dev) { return 0; }
int SDL_hid_get_feature_report(SDL_hid_device *dev, unsigned char *data, size_t length) { return 0; }
int SDL_hid_get_indexed_string(SDL_hid_device *dev, int string_index, wchar_t *string, size_t maxlen) { return 0; }
int SDL_hid_get_input_report(SDL_hid_device *dev, unsigned char *data, size_t length) { return 0; }
int SDL_hid_get_manufacturer_string(SDL_hid_device *dev, wchar_t *string, size_t maxlen) { return 0; }
int SDL_hid_get_product_string(SDL_hid_device *dev, wchar_t *string, size_t maxlen) { return 0; }
SDL_PropertiesID SDL_hid_get_properties(SDL_hid_device *dev) { return 0; }
int SDL_hid_get_report_descriptor(SDL_hid_device *dev, unsigned char *buf, size_t buf_size) { return 0; }
int SDL_hid_get_serial_number_string(SDL_hid_device *dev, wchar_t *string, size_t maxlen) { return 0; }
int SDL_hid_init(void) { return 0; }
SDL_hid_device * SDL_hid_open(unsigned short vendor_id, unsigned short product_id, const wchar_t *serial_number) { return 0; }
SDL_hid_device * SDL_hid_open_path(const char *path) { return 0; }
int SDL_hid_read(SDL_hid_device *dev, unsigned char *data, size_t length) { return 0; }
int SDL_hid_read_timeout(SDL_hid_device *dev, unsigned char *data, size_t length, int milliseconds) { return 0; }
int SDL_hid_send_feature_report(SDL_hid_device *dev, const unsigned char *data, size_t length) { return 0; }
int SDL_hid_set_nonblocking(SDL_hid_device *dev, int nonblock) { return 0; }
int SDL_hid_write(SDL_hid_device *dev, const unsigned char *data, size_t length) { return 0; }
void * SDL_malloc(size_t size) { return 0; }
int SDL_memcmp(const void *s1, const void *s2, size_t len) { return 0; }
void * SDL_memset4(void *dst, Uint32 val, size_t dwords) { return 0; }
Uint32 SDL_murmur3_32(const void *data, size_t len, Uint32 seed) { return 0; }
void SDL_qsort(void *base, size_t nmemb, size_t size, SDL_CompareCallback compare) { (void)0; }
void SDL_qsort_r(void *base, size_t nmemb, size_t size, SDL_CompareCallback_r compare, void *userdata) { (void)0; }
Sint32 SDL_rand(Sint32 n) { return 0; }
Uint32 SDL_rand_bits(void) { return 0; }
Uint32 SDL_rand_bits_r(Uint64 *state) { return 0; }
Sint32 SDL_rand_r(Uint64 *state, Sint32 n) { return 0; }
float SDL_randf(void) { return 0; }
float SDL_randf_r(Uint64 *state) { return 0; }
void * SDL_realloc(void *mem, size_t size) { return 0; }
int SDL_setenv_unsafe(const char *name, const char *value, int overwrite) { return 0; }
void SDL_srand(Uint64 seed) { (void)0; }
int SDL_unsetenv_unsafe(const char *name) { return 0; }
