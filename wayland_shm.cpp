#include <iostream>
#include <vector>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <stdexcept>

// The standard C headers
#include <wayland-client.h>

class WaylandClient {
public:
    wl_display* display = nullptr;
    wl_registry* registry = nullptr;
    wl_shm* shm = nullptr;
    wl_compositor* compositor = nullptr;
    wl_surface* surface = nullptr;
    wl_shell* shell = nullptr;
    wl_shell_surface* shell_surface = nullptr;

    WaylandClient() {
        display = wl_display_connect(nullptr);
        if (!display) throw std::runtime_error("Cannot connect to Wayland display. Is Weston running?");

        registry = wl_display_get_registry(display);
        
        // C++ friendly listener setup
        static const wl_registry_listener registry_listener = {
            [](void* data, wl_registry* reg, uint32_t id, const char* interface, uint32_t version) {
                auto* self = static_cast<WaylandClient*>(data);
                std::string iface(interface);
                if (iface == "wl_compositor")
                    self->compositor = (wl_compositor*)wl_registry_bind(reg, id, &wl_compositor_interface, 1);
                else if (iface == "wl_shm")
                    self->shm = (wl_shm*)wl_registry_bind(reg, id, &wl_shm_interface, 1);
                else if (iface == "wl_shell")
                    self->shell = (wl_shell*)wl_registry_bind(reg, id, &wl_shell_interface, 1);
            },
            [](void* data, wl_registry* reg, uint32_t id) {}
        };

        wl_registry_add_listener(registry, &registry_listener, this);
        wl_display_roundtrip(display);
    }

    ~WaylandClient() {
        if (display) wl_display_disconnect(display);
    }
};

int create_shm_fd(off_t size) {
    // memfd_create is the modern way to do shm without a file path
    int fd = memfd_create("wayland_shm_buffer", MFD_CLOEXEC);
    if (fd < 0) return -1;
    if (ftruncate(fd, size) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int main() {
    try {
        WaylandClient app;

        // 1. Set dimensions to match your Weston output (from your log)
        int screen_w = 1024;
        int screen_h = 600;
        int stride = screen_w * 4;
        int total_size = stride * screen_h;

        // 2. Your actual data dimensions
        int rect_w = 400;
        int rect_h = 300;

        // Create the buffer for the WHOLE screen
        int fd = create_shm_fd(total_size);
        uint32_t *fb_data = (uint32_t *)mmap(nullptr, total_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

        wl_shm_pool *pool = wl_shm_create_pool(app.shm, fd, total_size);
        // The buffer is now 1024x600
        wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, screen_w, screen_h, stride, WL_SHM_FORMAT_XRGB8888);

        app.surface = wl_compositor_create_surface(app.compositor);
        app.shell_surface = wl_shell_get_shell_surface(app.shell, app.surface);

        // Use Fullscreen to snap the 1024x600 buffer to the 1024x600 screen
        wl_shell_surface_set_fullscreen(app.shell_surface, WL_SHELL_SURFACE_FULLSCREEN_METHOD_DEFAULT, 0, NULL);

        // State variables to track color and brightness
        static int channel = 0; // 0: Blue, 1: Green, 2: Red
        static uint8_t brightness = 0;

        // Clear the "Canvas" (make it black or transparent)
        std::memset(fb_data, 0, total_size);

        int offset_x = (screen_w / 2) - (rect_w / 2);
        int offset_y = (screen_h / 2) - (rect_h / 2);

        while (wl_display_dispatch(app.display) != -1) {
            std::memset(fb_data, 0, total_size);

            // 1. Increment brightness
            brightness++; 
            
            // 2. If brightness wraps around to 0, switch to the next color channel
            if (brightness == 0) {
                channel = (channel + 1) % 3;
            }

            // 3. Construct the pixel based on the current channel
            uint32_t current_pixel = 0xFF000000; // Start with Opaque Alpha
            if (channel == 0)      current_pixel |= brightness;             // Blue (0x000000BB)
            else if (channel == 1) current_pixel |= (brightness << 8);      // Green (0x0000GG00)
            else if (channel == 2) current_pixel |= (brightness << 16);     // Red (0x00RR0000)

            // 4. Draw the rectangle at origin (0,0)
            for (int y = 0; y < rect_h; y++) {
                for (int x = 0; x < rect_w; x++) {
                    // fb_data[y * screen_w + x] = current_pixel;
                    fb_data[(y + offset_y) * screen_w + (x + offset_x)] = current_pixel;
                }
            }

            wl_surface_attach(app.surface, buffer, 0, 0);
            wl_surface_damage(app.surface, offset_x, offset_y, rect_w, rect_h);
            wl_surface_commit(app.surface);

            usleep(5000); // 5ms for a faster, smoother pulse
        }
    }
    catch (const std::exception &e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}