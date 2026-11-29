#ifdef __ANDROID__
#define VK_USE_PLATFORM_ANDROID_KHR 1 // vkCreateAndroidSurfaceKHR's types, before Granite's Vulkan headers
#endif
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include "gs/gpu/gpu_window_presenter.h"
#include "gs/gpu/native/shaders/present_scale_spv.h"
#include "thread_id.hpp"
#include "wsi.hpp"
#ifdef _WIN32
#include <vulkan/vulkan_win32.h>
#else
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#endif
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
#ifdef _WIN32
using NativeWindow=HWND;
// Granite's WSI asks its platform for the surface and its size; here that is the viewer's window.
class WindowPlatform final : public Vulkan::WSIPlatform {
public:
    explicit WindowPlatform(HWND window):window_(window) {}
    VkSurfaceKHR create_surface(VkInstance instance,VkPhysicalDevice) override {
        const auto create=reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(vkGetInstanceProcAddr(instance,"vkCreateWin32SurfaceKHR"));
        if(!create)return VK_NULL_HANDLE;
        VkWin32SurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        info.hinstance=GetModuleHandleA(nullptr);info.hwnd=window_;
        VkSurfaceKHR surface=VK_NULL_HANDLE;
        return create(instance,&info,nullptr,&surface)==VK_SUCCESS?surface:VK_NULL_HANDLE;
    }
    std::vector<const char*> get_instance_extensions() override {return {"VK_KHR_surface","VK_KHR_win32_surface"};}
    uint32_t get_surface_width() override {return width_;}
    uint32_t get_surface_height() override {return height_;}
    bool alive(Vulkan::WSI&) override {return true;}
    void poll_input() override {}
    void poll_input_async(Granite::InputTrackerHandler*) override {}
    uintptr_t get_native_window() override {return reinterpret_cast<uintptr_t>(window_);}
    // The client area's size; a change makes the WSI build the swapchain again at the next frame.
    void size(unsigned width,unsigned height) {
        if(width==width_ && height==height_)return;
        width_=width;height_=height;resize=true;
    }
private:
    HWND window_;unsigned width_=1,height_=1;
};
#else
using NativeWindow=SDL_Window*;
// The same on SDL's window (host/sdl/sdl_viewer_window.h). On Android the surface is made here from the
// window's ANativeWindow through the renderer's own Vulkan loader, so a custom driver (Turnip, loaded by
// libadrenotools) draws and presents alike; elsewhere SDL makes it for its platform (X11, Wayland).
class WindowPlatform final : public Vulkan::WSIPlatform {
public:
    explicit WindowPlatform(SDL_Window* window):window_(window) {}
    VkSurfaceKHR create_surface(VkInstance instance,VkPhysicalDevice) override {
        VkSurfaceKHR surface=VK_NULL_HANDLE;
#ifdef __ANDROID__
        auto* native=static_cast<ANativeWindow*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window_),SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER,nullptr));
        const auto create=reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(vkGetInstanceProcAddr(instance,"vkCreateAndroidSurfaceKHR"));
        if(!native || !create)return VK_NULL_HANDLE;
        VkAndroidSurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        info.window=native;
        return create(instance,&info,nullptr,&surface)==VK_SUCCESS?surface:VK_NULL_HANDLE;
#else
        return SDL_Vulkan_CreateSurface(window_,instance,nullptr,&surface)?surface:VK_NULL_HANDLE;
#endif
    }
#ifndef __ANDROID__
    void destroy_surface(VkInstance instance,VkSurfaceKHR surface) override {SDL_Vulkan_DestroySurface(instance,surface,nullptr);}
#endif
    std::vector<const char*> get_instance_extensions() override {return GpuWindowPresenter::instanceExtensions();}
    uint32_t get_surface_width() override {return width_;}
    uint32_t get_surface_height() override {return height_;}
    bool alive(Vulkan::WSI&) override {return true;}
    void poll_input() override {}
    void poll_input_async(Granite::InputTrackerHandler*) override {}
    uintptr_t get_native_window() override {return reinterpret_cast<uintptr_t>(window_);}
    void size(unsigned width,unsigned height) {
        if(width==width_ && height==height_)return;
        width_=width;height_=height;resize=true;
    }
private:
    SDL_Window* window_;unsigned width_=1,height_=1;
};
#endif

VkOffset3D corner(int x,int y) {return {x,y,0};}
VkOffset3D extent(int width,int height) {return {width,height,1};}

// BT2_SHARP_SCALING=0: the bilinear stretch as before (for comparing pictures).
bool sharpScaling() {static const bool on=!(std::getenv("BT2_SHARP_SCALING") && std::string_view(std::getenv("BT2_SHARP_SCALING"))=="0");return on;}

// The picture scaled to `width` x `height` by Lanczos-2 (shaders/present_scale.comp) into `scaled`, left in
// TRANSFER_SRC_OPTIMAL. The picture is first copied into `copy`, an image of the presenter's own, so the renderer's
// picture keeps its layout.
void scaleSharp(Vulkan::Device& device,Vulkan::CommandBuffer& cmd,const Vulkan::Image& picture,unsigned width,unsigned height,
                Vulkan::ImageHandle& copy,Vulkan::ImageHandle& scaled) {
    const unsigned w=picture.get_width(),h=picture.get_height();
    if(!copy || copy->get_width()!=w || copy->get_height()!=h) {
        auto info=Vulkan::ImageCreateInfo::immutable_2d_image(w,h,VK_FORMAT_R8G8B8A8_UNORM);
        info.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
        copy=device.create_image(info);
    }
    if(!scaled || scaled->get_width()!=width || scaled->get_height()!=height) {
        auto info=Vulkan::ImageCreateInfo::immutable_2d_image(width,height,VK_FORMAT_R8G8B8A8_UNORM);
        info.usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
        scaled=device.create_image(info);
    }
    cmd.image_barrier(*copy,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,0,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
    cmd.blit_image(*copy,picture,corner(0,0),extent(int(w),int(h)),corner(0,0),extent(int(w),int(h)),0,0,0,0,1,VK_FILTER_NEAREST);
    cmd.image_barrier(*copy,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    cmd.image_barrier(*scaled,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
        VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,0,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
    Vulkan::ResourceLayout layout;
    layout.sets[0].sampled_image_mask=1u;layout.sets[0].storage_image_mask=2u;layout.sets[0].fp_mask=3u;
    layout.sets[0].meta[0].array_size=1;layout.sets[0].meta[1].array_size=1;
    struct {std::int32_t size[2],source_size[2];float step[2];} push{{int(width),int(height)},{int(w),int(h)},{float(w)/float(width),float(h)/float(height)}};
    layout.push_constant_size=sizeof push;
    cmd.set_program(device.request_program(present_scale_spv,sizeof present_scale_spv,&layout));
    cmd.set_texture(0,0,copy->get_view(),Vulkan::StockSampler::NearestClamp);
    cmd.set_storage_texture(0,1,scaled->get_view());
    cmd.push_constants(&push,0,sizeof push);
    cmd.dispatch((width+7)/8,(height+7)/8,1);
    cmd.image_barrier(*scaled,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
}
}

std::vector<const char*> GpuWindowPresenter::instanceExtensions() {
#ifdef _WIN32
    return {"VK_KHR_surface","VK_KHR_win32_surface"};
#elif defined(__ANDROID__)
    return {"VK_KHR_surface","VK_KHR_android_surface"};
#else
    // What SDL's video driver needs for its surfaces (on Android: VK_KHR_surface, VK_KHR_android_surface).
    if(!SDL_InitSubSystem(SDL_INIT_VIDEO))throw std::runtime_error(std::string("GPU presenter: SDL video: ")+SDL_GetError());
    Uint32 count=0;
    const char* const* names=SDL_Vulkan_GetInstanceExtensions(&count);
    if(!names)throw std::runtime_error(std::string("GPU presenter: no Vulkan surface extensions: ")+SDL_GetError());
    return std::vector<const char*>(names,names+count);
#endif
}

struct GpuWindowPresenter::State {
    NativeWindow window=nullptr;
    std::unique_ptr<WindowPlatform> platform;
    std::unique_ptr<Vulkan::WSI> wsi;
    Vulkan::ImageHandle enlarged; // The picture at whole multiples of its size, kept while the size stays.
    int mode=0; // The present_mode the swapchain has.
    Vulkan::ImageHandle copy,scaled; // scaleSharp: the picture copied to be sampled, and scaled; kept while the sizes stay.
    ~State() {enlarged.reset();copy.reset();scaled.reset();wsi.reset();} // The swapchain goes before its platform.
};

GpuWindowPresenter::GpuWindowPresenter(Vulkan::ContextHandle context,Vulkan::DeviceHandle device,std::function<Vulkan::ImageHandle()> renderer_picture,
                                       std::function<void(const std::function<void()>&)> around_frame,std::function<void()> before_change)
    :state_(std::make_unique<State>()),context_(std::move(context)),device_(std::move(device)),
     renderer_picture_(std::move(renderer_picture)),around_frame_(std::move(around_frame)),before_change_(std::move(before_change)),thread_([this]{run();}) {}

GpuWindowPresenter::~GpuWindowPresenter() {
    {std::lock_guard guard(lock_);stop_=true;}
    changed_.notify_all();
    thread_.join();
    if(device_)device_->wait_idle();
    state_.reset();
}

namespace {
Vulkan::PresentMode presentMode(int mode) {
    switch(mode) {
    case 1:return Vulkan::PresentMode::SyncToVBlank;
    case 2:return Vulkan::PresentMode::UnlockedNoTearing;
    case 3:return Vulkan::PresentMode::UnlockedForceTearing;
    default:return Vulkan::PresentMode::UnlockedMaybeTear; // Our pacer decides when a picture appears.
    }
}
}

void GpuWindowPresenter::show(void* window,const DisplayFrame* frame,Rect at,unsigned client_width,unsigned client_height,bool smooth,
                              const DisplayFrame& status,Rect status_at) {
    Request request;
    request.window=window;request.at=at;request.client_width=client_width;request.client_height=client_height;request.smooth=smooth;
    request.status=status;request.status_at=status_at;
    if(frame)request.frame=*frame;else request.picture=renderer_picture_();
    {
        std::lock_guard guard(lock_);
        if(failure_) {auto failure=failure_;failure_=nullptr;std::rethrow_exception(failure);}
        layout_.emplace();layout_->window=window;layout_->at=at;layout_->client_width=client_width;layout_->client_height=client_height;layout_->smooth=smooth;
        layout_->status=status;layout_->status_at=status_at; // The status line (frame rate, fast forward) on every picture.
        if(next_at_) {request.present_at=*next_at_;next_at_.reset();}
        request.due=std::max(std::chrono::steady_clock::now(),request.present_at);request.free_run=free_run_;
        request.queued_us=std::chrono::duration_cast<std::chrono::microseconds>(request.due.time_since_epoch()).count();
        if(pending_.size()==2)pending_.back()=std::move(request);else pending_.push_back(std::move(request));
    }
    changed_.notify_all();
}

bool GpuWindowPresenter::showPicture(Vulkan::ImageHandle picture,std::chrono::steady_clock::duration after) {
    {
        std::lock_guard guard(lock_);
        if(!layout_ || failure_)return false;
        Request request=*layout_;
        request.picture=std::move(picture);request.after_last=after;
        request.due=std::chrono::steady_clock::now();
        request.queued_us=std::chrono::duration_cast<std::chrono::microseconds>(request.due.time_since_epoch()).count();
        if(pending_.size()==2)pending_.back()=std::move(request);else pending_.push_back(std::move(request));
    }
    changed_.notify_all();
    return true;
}

bool GpuWindowPresenter::showAgain(const DisplayFrame& status) {
    {
        std::lock_guard guard(lock_);
        if(!last_shown_ || failure_ || !pending_.empty())return false;
        Request request=*last_shown_;
        request.status=status;request.status_at={request.at.x+6,request.at.y+4,int(status.width),int(status.height)};
        request.due=std::chrono::steady_clock::now();request.present_at={};request.after_last.reset();request.free_run=true;
        request.queued_us=std::chrono::duration_cast<std::chrono::microseconds>(request.due.time_since_epoch()).count();
        pending_.push_back(std::move(request));
    }
    changed_.notify_all();
    return true;
}

void GpuWindowPresenter::run() {
    Util::register_thread_index(thread_index);
    for(;;) {
        Request request;
        {
            std::unique_lock guard(lock_);
            changed_.wait(guard,[this]{return !pending_.empty() || stop_;});
            if(pending_.empty())return;
            request=std::move(pending_.front());pending_.pop_front();
        }
        try {
            bool presenting=false;Vulkan::Fence copied;
            const auto started=std::max(std::chrono::steady_clock::now(),request.due);
            around_frame_([&]{presenting=present(request,copied);});
            if(!presenting)continue;
            // A picture scheduled ahead is ready now (copied, its frame ended) and waits for its time, so only its
            // present comes then (a newer picture handed over meanwhile queues behind it). Its time: a field after
            // the last picture, or a steady time after it was handed over that covers its GPU work (header). The GPU
            // work is timed from when this thread took the picture: a picture that waited behind another would
            // otherwise count its wait, and hold the pictures after it longer, and they would keep waiting.
            if(copied)copied->wait();
            const auto done=std::chrono::steady_clock::now();
            // A free run's pictures (fast loading saturates the GPU: about 60 ms each) would hold the paced ones after
            // it for 120 pictures; they are presented when done.
            const auto at=request.after_last?last_present_+*request.after_last:request.free_run?done:request.due+usualCompletion(done-started);
            {
                // A wait's wake-up on Windows is late by up to the system's timer tick (about 0.9 ms measured, the
                // in-between picture then 17.6 instead of 16.7 ms after the flip's): the last millisecond is waited
                // for by yielding, as the frame pacer does.
                std::unique_lock guard(lock_);
                const auto early=at-std::chrono::milliseconds(1);
                while(!stop_ && std::chrono::steady_clock::now()<early)changed_.wait_until(guard,early);
                if(stop_)return;
            }
#ifdef _WIN32
            while(std::chrono::steady_clock::now()<at)YieldProcessor();
#else
            while(std::chrono::steady_clock::now()<at)std::this_thread::yield();
#endif
            last_present_=std::chrono::steady_clock::now();
            if(!state_->wsi->end_frame()) {
#ifndef _WIN32
                lost();continue; // (Android: the surface went with the app's window; the next picture makes a new one)
#endif
                throw std::runtime_error("GPU presenter: presenting failed");
            }
            logPresent(request.queued_us,done);
            std::lock_guard guard(lock_);last_shown_=std::move(request);
        }
        catch(...) {std::lock_guard guard(lock_);if(!failure_)failure_=std::current_exception();}
    }
}

std::chrono::steady_clock::duration GpuWindowPresenter::usualCompletion(std::chrono::steady_clock::duration took) {
    completion_[completion_next_++%completion_.size()]=std::max(took,std::chrono::steady_clock::duration::zero());
    completion_count_=std::min(completion_count_+1,completion_.size());
    auto recent=completion_;std::sort(recent.begin(),recent.begin()+completion_count_);
    return recent[std::min(completion_count_-1,completion_count_*99/100)]+std::chrono::microseconds(500);
}

void GpuWindowPresenter::logPresent(long long queued_us,std::chrono::steady_clock::time_point done) {
#ifndef _WIN32
    (void)queued_us;(void)done; // (DXGI's frame statistics: Windows only)
#else
    static std::ofstream log=[] {const char* p=std::getenv("BT2_LATENCY_LOG");return p?std::ofstream(std::string(p)+".presents"):std::ofstream();}();
    if(!log.is_open())return;
    const auto now_us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::uint64_t last=0,shown=0;std::int64_t shown_qpc=0;
    if(!state_->wsi->get_dxgi_frame_statistics(last,shown,shown_qpc))return;
    log<<"present,"<<last<<','<<queued_us<<','<<now_us<<','<<std::chrono::duration_cast<std::chrono::microseconds>(done.time_since_epoch()).count()<<'\n';
    static std::uint64_t logged_shown=0;
    if(shown!=logged_shown) {
        // The steady clock counts QueryPerformanceCounter's ticks on Windows: the same time base.
        static const long long frequency=[] {LARGE_INTEGER f;QueryPerformanceFrequency(&f);return f.QuadPart;}();
        log<<"shown,"<<shown<<','<<static_cast<long long>(static_cast<double>(shown_qpc)*1e6/static_cast<double>(frequency))<<'\n';
        logged_shown=shown;
    }
#endif
}

bool GpuWindowPresenter::present(const Request& request,Vulkan::Fence& done) {
    void* window=request.window;const Rect at=request.at;const bool smooth=request.smooth;
    const unsigned client_width=request.client_width,client_height=request.client_height;
    const DisplayFrame* frame=request.frame?&*request.frame:nullptr;
    const DisplayFrame& status=request.status;const Rect status_at=request.status_at;
    auto& s=*state_;
#ifdef _WIN32
    // A minimized window has no area to present to (its swapchain cannot be made at its size): the picture is skipped,
    // and the game goes on; the next picture after the window is restored is shown. The "waiting for the other player"
    // line of an online battle repeats the last picture at its old size, which once stalled a minimized game.
    if(IsIconic(static_cast<HWND>(window)))return false;
#endif
    if(!s.wsi || s.window!=static_cast<NativeWindow>(window)) { // The first picture (or a new window or surface): its swapchain.
        s.wsi.reset();
        s.window=static_cast<NativeWindow>(window);
        s.platform=std::make_unique<WindowPlatform>(s.window);
        s.platform->size(client_width,client_height);
        s.wsi=std::make_unique<Vulkan::WSI>();
        s.wsi->set_platform(s.platform.get());
        // The chosen presentation (present_mode); automatic leaves when a picture appears to our pacer.
        s.wsi->set_present_mode(presentMode(present_mode));s.mode=present_mode;
        s.wsi->set_backbuffer_format(Vulkan::BackbufferFormat::UNORM); // The picture's values as they are.
        s.wsi->set_extra_usage_flags(VK_IMAGE_USAGE_TRANSFER_DST_BIT);   // Pictures are copied in.
        s.wsi->set_end_frame_context_by_caller(true); // Ended in around_frame, presented after it (run).
        if(!s.wsi->init_from_existing_context(context_) || !s.wsi->init_device(device_) || !s.wsi->init_surface_swapchain())
            throw std::runtime_error("GPU presenter: no swapchain for the window");
        // On Windows the picture goes out through a DXGI flip-model swapchain (granite_dxgi_copy_target.patch),
        // presented on D3D12's queue without holding the Vulkan device: it is shown at the display's refresh,
        // without tearing. With the setting "Variable refresh rate" (BT2_VARIABLE_REFRESH=1) it is presented at
        // once, tearing allowed: a VRR display then refreshes when the picture comes, so each picture stays exactly
        // its time. A fixed refresh rounds it to whole refreshes instead (at 144 Hz a field's picture stays 2 or 3
        // refreshes, 13.9 or 20.8 ms: uneven motion) and queues it behind the last (docs/plans/graphics/
        // HIGH_FRAME_RATE_PLAN.md, the user's report of 2026-11-03).
        static const bool variable_refresh=std::getenv("BT2_VARIABLE_REFRESH") && std::string_view(std::getenv("BT2_VARIABLE_REFRESH"))=="1";
        if(s.wsi->uses_dxgi() && !variable_refresh)s.wsi->set_present_mode(Vulkan::PresentMode::SyncToVBlank);
    }
    s.platform->size(client_width,client_height);
    if(const int mode=present_mode;mode!=s.mode) {s.wsi->set_present_mode(presentMode(mode));s.mode=mode;}
    auto& device=*device_;
    if(!s.wsi->begin_frame()) {
#ifndef _WIN32
        lost();return false; // A surface that went with the app's window (Android): a new swapchain at the next picture.
#endif
        throw std::runtime_error("GPU presenter: the swapchain was lost");
    }
    // The source: a picture of the processor's uploaded for this frame, or the renderer's scanout.
    Vulkan::ImageHandle uploaded,status_image;
    const auto upload=[&](const DisplayFrame& picture) {
        auto info=Vulkan::ImageCreateInfo::immutable_2d_image(picture.width,picture.height,VK_FORMAT_B8G8R8A8_UNORM);
        info.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT;info.initial_layout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        const Vulkan::ImageInitialData data{picture.bgra.data(),0,0};
        return device.create_image(info,&data);
    };
    const Vulkan::Image* source=nullptr;
    if(frame) {if(frame->width)uploaded=upload(*frame);source=uploaded.get();}
    else source=request.picture.get();
    if(status.width)status_image=upload(status);
    auto& target=device.get_swapchain_view().get_image();
    const int width=int(target.get_width()),height=int(target.get_height());
    auto cmd=device.request_command_buffer();
    cmd->image_barrier(target,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_PIPELINE_STAGE_2_NONE,0,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkClearValue black{};
    cmd->clear_image(target,black);
    cmd->barrier(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
    // A rectangle of the source copied into one of the target, both cut to the target's area.
    const auto blit=[&](const Vulkan::Image& from,Rect to,VkFilter filter) {
        const int x0=std::max(to.x,0),y0=std::max(to.y,0),x1=std::min(to.x+to.width,width),y1=std::min(to.y+to.height,height);
        if(x0>=x1 || y0>=y1 || to.width<=0 || to.height<=0)return;
        const double sx=double(from.get_width())/to.width,sy=double(from.get_height())/to.height;
        const int u0=int((x0-to.x)*sx+0.5),v0=int((y0-to.y)*sy+0.5),u1=int((x1-to.x)*sx+0.5),v1=int((y1-to.y)*sy+0.5);
        if(u0>=u1 || v0>=v1)return;
        cmd->blit_image(target,from,corner(x0,y0),extent(x1-x0,y1-y0),corner(u0,v0),extent(u1-u0,v1-v0),0,0,0,0,1,filter);
    };
    // An enlargement by less than twice in both directions (the 4x picture on a 4K screen: 1.5 x 1.2) is resampled by
    // Lanczos-2 (scaleSharp): bilinear made every edge soft (the user, 2026-11-10). A picture made smaller stays
    // bilinear (the filter's fixed 4 x 4 footprint is for enlarging).
    const bool sharp=source && smooth && sharpScaling() && at.width>0 && at.height>0
                     && unsigned(at.width)>=source->get_width() && unsigned(at.height)>=source->get_height()
                     && unsigned(at.width)<2*source->get_width() && unsigned(at.height)<2*source->get_height()
                     && (unsigned(at.width)!=source->get_width() || unsigned(at.height)!=source->get_height());
    if(sharp) {
        scaleSharp(device,*cmd,*source,unsigned(at.width),unsigned(at.height),s.copy,s.scaled);
        source=s.scaled.get();
    }
    // A larger stretch that is not a whole multiple (widescreen, scaling off) is done in two steps: first the
    // largest whole multiple that fits, pixels copied, then the rest filtered. A plain filtered stretch
    // makes one-pixel lines thinner or thicker with where they fall, so thin edges pulse as the
    // picture moves; this way only the lines' edges are smoothed.
    else if(source && smooth && at.width>0 && at.height>0) {
        const unsigned kx=std::max(1u,unsigned(at.width)/source->get_width()),ky=std::max(1u,unsigned(at.height)/source->get_height());
        if(kx>1 || ky>1) {
            const unsigned w=source->get_width()*kx,h=source->get_height()*ky;
            if(!s.enlarged || s.enlarged->get_width()!=w || s.enlarged->get_height()!=h) {
                auto info=Vulkan::ImageCreateInfo::render_target(w,h,VK_FORMAT_R8G8B8A8_UNORM);
                info.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;info.initial_layout=VK_IMAGE_LAYOUT_UNDEFINED;
                s.enlarged=device.create_image(info);
            }
            auto& enlarged=*s.enlarged;
            cmd->image_barrier(enlarged,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,0,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT);
            cmd->blit_image(enlarged,*source,corner(0,0),extent(int(w),int(h)),corner(0,0),
                extent(int(source->get_width()),int(source->get_height())),0,0,0,0,1,VK_FILTER_NEAREST);
            cmd->image_barrier(enlarged,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
            source=&enlarged;
        }
    }
    if(source)blit(*source,at,smooth?VK_FILTER_LINEAR:VK_FILTER_NEAREST);
    if(status_image)blit(*status_image,status_at,VK_FILTER_NEAREST);
    cmd->image_barrier(target,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_NONE,0);
    cmd->swapchain_touch_in_stages(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT);
    device.submit(cmd,&done);
    if(before_change_)before_change_();
    device.end_frame_context();
    return true;
}

// The window's surface went with the app's window (Android in the background): the swapchain is let go, and the next
// picture makes a new one. On the presenter's thread.
void GpuWindowPresenter::lost() {
    auto& s=*state_;
    if(!s.wsi)return;
    if(device_)device_->wait_idle();
    s.enlarged.reset();s.copy.reset();s.scaled.reset();s.wsi.reset();s.platform.reset();
}
