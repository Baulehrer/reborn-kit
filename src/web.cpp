#include "web.hpp"

#include <SDL3/SDL.h>
#include <emscripten.h>

// The page (packaging/web.html) has the other half.

// A hidden page gets no pictures, but the program should go on.
EM_ASYNC_JS(void, reborn_next_picture, (), {
    await new Promise(done => document.hidden ? setTimeout(done, 100) : requestAnimationFrame(done));
});
EM_ASYNC_JS(void, reborn_wait, (int milliseconds), { await new Promise(done => setTimeout(done, milliseconds)); });

EM_JS(void, reborn_choose, (const char* kinds, int folder), {
    const input = document.createElement("input");
    input.type = "file";
    input.multiple = true;
    const list = UTF8ToString(kinds);
    if (folder) {
        input.webkitdirectory = true;
    } else if (list != "*") {
        input.accept = list.split(";").map(kind => "." + kind).join(",");
    }
    input.onchange = async () => {
        Module.rebornChosen = (Module.rebornChosen || 0) + 1;
        const root = "/tmp/chosen/" + Module.rebornChosen;
        for (const file of input.files) {
            const path = root + "/" + (file.webkitRelativePath || file.name);
            FS.mkdirTree(path.slice(0, path.lastIndexOf("/")));
            FS.writeFile(path, new Uint8Array(await file.arrayBuffer()));
            if (!folder) {
                Module.ccall("reborn_web_chosen", null, ["string"], [path]);
            }
        }
        if (folder && input.files.length) {
            Module.ccall("reborn_web_chosen", null, ["string"], [root]);
        }
        Module.ccall("reborn_web_chosen", null, ["string"], [""]);
    };
    input.click();
});

EM_JS(void, reborn_download, (const char* name, const void* bytes, int size), {
    const link = document.createElement("a");
    link.href = URL.createObjectURL(new Blob([HEAPU8.slice(bytes, bytes + size)]));
    link.download = UTF8ToString(name);
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);
});

namespace {
std::vector<std::filesystem::path> chosen;
std::function<void(std::vector<std::filesystem::path>)> answer;
}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void reborn_web_chosen(const char* path) {
    if (*path != '\0') {
        chosen.emplace_back(path);
    } else if (answer) {
        answer(std::exchange(chosen, {}));
    }
}

namespace reborn::web {

void start() {
    // The kit waits for itself: SDL would wait at places from which the program cannot be continued.
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
}

void nextPicture() { reborn_next_picture(); }
void wait(int milliseconds) { reborn_wait(milliseconds); }

void choose(const std::string& kinds, bool folder, std::function<void(std::vector<std::filesystem::path>)> done) {
    chosen.clear();
    answer = std::move(done);
    reborn_choose(kinds.c_str(), folder ? 1 : 0);
}

void forget(const std::vector<std::filesystem::path>& files) {
    for (const auto& file : files) {
        const std::string name = file.string();
        std::error_code ignored;
        if (name.starts_with("/tmp/chosen/") || name.starts_with("/tmp/filedrop/")) {
            std::filesystem::remove_all(file, ignored);
        }
    }
}

void download(const std::string& file) {
    std::size_t size = 0;
    if (void* bytes = SDL_LoadFile(file.c_str(), &size)) {
        reborn_download(file.c_str() + file.rfind('/') + 1, bytes, static_cast<int>(size));
        SDL_free(bytes);
    }
}

void showLicences() {
    EM_ASM({ Module.rebornShow("licences"); });
}

}  // namespace reborn::web
