#include "host_common.hpp"
#include <fcntl.h>
#include <io.h>
#include <wasmtime.h>
void checked(wasmtime_error_t *err) {
  if (!err)
    return;
  wasm_name_t msg;
  wasmtime_error_message(err, &msg);
  S why(msg.data, msg.size);
  wasm_byte_vec_delete(&msg);
  wasmtime_error_delete(err);
  throw std::runtime_error(why);
}
struct Engine {
  static constexpr int limit = 32 << 20;
  wasm_engine_t *engine = nullptr;
  wasmtime_module_t *module = nullptr;
  wasmtime_linker_t *linker = nullptr;
  int w, h, frame = 0, mx = 0, my = 0, state[256]{};
  bool down = false, again = false, exited = false;
  int status = 1, cursor = 0, budget = 0, draws = 0;
  std::set<int> keys;
  std::map<int, int> live, spare;
  HDC canvas = nullptr;
  struct Hook {
    Engine *host;
    S name;
  };
  std::vector<std::unique_ptr<Hook>> hooks;

  int draw(int op, int a, int b, int c, int d, int color, const S &text = "") {
    if (op >= 0 && op <= 4) {
      require(++draws <= 10000 && color >= 0 && color <= 0xffffff,
              "drawing limit or invalid color");
      if (!canvas)
        return 0;
      auto rgb = RGB((color >> 16) & 255, (color >> 8) & 255, color & 255);
      auto plus = [](int x, int64_t y) {
        return int(std::clamp<int64_t>(x + y, -10000000, 10000000));
      };
      SetDCBrushColor(canvas, rgb);
      if (op == 0 || op == 2) {
        RECT r =
            op == 0 ? RECT{0, 0, w, h} : RECT{a, b, plus(a, c), plus(b, d)};
        FillRect(canvas, &r, (HBRUSH)GetStockObject(DC_BRUSH));
      } else if (op == 1) {
        auto pen = CreatePen(PS_SOLID, 2, rgb);
        auto old = SelectObject(canvas, pen);
        MoveToEx(canvas, a, b, nullptr);
        LineTo(canvas, c, d);
        SelectObject(canvas, old);
        DeleteObject(pen);
      } else if (op == 3) {
        Ellipse(canvas, plus(a, -int64_t(c)), plus(b, -int64_t(c)), plus(a, c),
                plus(b, c));
      } else {
        auto label = path(text).wstring();
        SetTextColor(canvas, rgb);
        TextOutW(canvas, a, b, label.data(), (int)label.size());
      }
      return 0;
    }
    switch (op) {
    case 5:
      return w;
    case 6:
      return h;
    case 7:
      return frame;
    case 8:
      return mx;
    case 9:
      return my;
    case 10:
      return down;
    case 11:
      return keys.count(a) != 0;
    case 12:
      again = true;
      return 0;
    case 13:
    case 14:
      require(a >= 0 && a < 256, "invalid state slot");
      if (op == 14)
        state[a] = b;
      return state[a];
    default:
      throw std::runtime_error("unknown window operation");
    }
  }
  int invoke(S name, wasmtime_caller_t *caller, const wasmtime_val_t *args) {
    auto a = [&](int i) { return args[i].of.i32; };
    if (name == "exit") {
      exited = true;
      status = a(0);
      throw std::runtime_error("Nux exit");
    }
    if (name == "app_call")
      return draw(a(0), a(1), a(2), a(3), a(4), a(5));
    if (name == "free") {
      spare[a(0)] = live.at(a(0));
      live.erase(a(0));
      return 0;
    }
    auto ctx = wasmtime_caller_context(caller);
    wasmtime_extern_t ext;
    require(wasmtime_caller_export_get(caller, "memory", 6, &ext) &&
                ext.kind == WASMTIME_EXTERN_MEMORY,
            "missing memory");
    auto mem = ext.of.memory;
    auto size = wasmtime_memory_data_size(ctx, &mem);
    if (name == "alloc") {
      auto bytes = args[0].of.i64;
      if (bytes <= 0 || bytes > limit)
        return 0;
      int n = (int(bytes) + 7) & ~7;
      for (auto [p, k] : spare)
        if (k >= n) {
          spare.erase(p);
          live[p] = k;
          return p;
        }
      if (spare.size() + live.size() >= 4096)
        return 0;
      if (!cursor) {
        require(wasmtime_caller_export_get(caller, "__heap_base", 11, &ext) &&
                    ext.kind == WASMTIME_EXTERN_GLOBAL,
                "missing heap");
        wasmtime_val_t base;
        wasmtime_global_get(ctx, &ext.of.global, &base);
        require(base.kind == WASMTIME_I32, "invalid heap base");
        cursor = base.of.i32;
      }
      if (cursor <= 0 || cursor > limit - n)
        return 0;
      int p = cursor;
      cursor += n;
      if (cursor > size) {
        uint64_t prev;
        checked(wasmtime_memory_grow(ctx, &mem, (cursor - size + 65535) / 65536,
                                     &prev));
      }
      live[p] = n;
      return p;
    }
    bool label = name == "app_text";
    int p = a(label ? 3 : 0), n = a(label ? 4 : 1);
    require(p >= 0 && n >= 0 && n <= budget && size_t(p) + n <= size &&
                (!label || n <= 4096),
            "invalid output range");
    budget -= n;
    S bytes((char *)wasmtime_memory_data(ctx, &mem) + p, n);
    if (label)
      return draw(4, a(0), a(1), 0, 0, a(2), bytes);
    std::cout.write(bytes.data(), n);
    require(bool(std::cout), "output failed");
    return 0;
  }
  static wasm_trap_t *callback(void *env, wasmtime_caller_t *caller,
                               const wasmtime_val_t *args, size_t,
                               wasmtime_val_t *out, size_t count) {
    auto &h = *(Hook *)env;
    try {
      int r = h.host->invoke(h.name, caller, args);
      if (count) {
        out->kind = WASMTIME_I32;
        out->of.i32 = r;
      }
      return nullptr;
    } catch (const std::exception &e) {
      return wasmtime_trap_new(e.what(), strlen(e.what()));
    }
  }
  void api(S name, int count, bool result) {
    wasm_valtype_vec_t args, ret;
    wasm_valtype_vec_new_uninitialized(&args, count);
    for (int i = 0; i < count; ++i)
      args.data[i] = wasm_valtype_new(name == "alloc" ? WASM_I64 : WASM_I32);
    wasm_valtype_vec_new_uninitialized(&ret, result ? 1 : 0);
    if (result)
      ret.data[0] = wasm_valtype_new(WASM_I32);
    auto type = wasm_functype_new(&args, &ret);
    hooks.push_back(std::make_unique<Hook>(Hook{this, name}));
    name = "nux_" + name;
    checked(wasmtime_linker_define_func(linker, "env", 3, name.data(),
                                        name.size(), type, callback,
                                        hooks.back().get(), nullptr));
    wasm_functype_delete(type);
  }
  Engine(const Bundle &b) : w(b.meta["width"]), h(b.meta["height"]) {
    auto cfg = wasm_config_new();
    wasmtime_config_consume_fuel_set(cfg, true);
    engine = wasm_engine_new_with_config(cfg);
    checked(wasmtime_module_new(engine, (const uint8_t *)b.wasm.data(),
                                b.wasm.size(), &module));
    linker = wasmtime_linker_new(engine);
    api("write", 2, false);
    api("exit", 1, false);
    api("alloc", 1, true);
    api("free", 1, false);
    if (b.meta["mode"] == "window") {
      api("app_call", 6, true);
      api("app_text", 5, true);
    }
  }
  ~Engine() {
    wasmtime_linker_delete(linker);
    wasmtime_module_delete(module);
    wasm_engine_delete(engine);
  }
  void tick() {
    live.clear();
    spare.clear();
    cursor = draws = 0;
    budget = 1 << 20;
    exited = again = false;
    auto store =
        std::unique_ptr<wasmtime_store_t, decltype(&wasmtime_store_delete)>(
            wasmtime_store_new(engine, nullptr, nullptr),
            wasmtime_store_delete);
    wasmtime_store_limiter(store.get(), limit, 4096, 1, 4, 1);
    auto ctx = wasmtime_store_context(store.get());
    checked(wasmtime_context_set_fuel(ctx, 20000000));
    wasmtime_instance_t instance;
    wasm_trap_t *trap = nullptr;
    checked(wasmtime_linker_instantiate(linker, ctx, module, &instance, &trap));
    require(!trap, "module initialization trapped");
    wasmtime_extern_t start;
    require(
        wasmtime_instance_export_get(ctx, &instance, "nux_start", 9, &start) &&
            start.kind == WASMTIME_EXTERN_FUNC,
        "missing entry");
    auto err =
        wasmtime_func_call(ctx, &start.of.func, nullptr, 0, nullptr, 0, &trap);
    if (trap)
      wasm_trap_delete(trap);
    if (!exited) {
      checked(err);
      throw std::runtime_error("application trapped or failed to exit");
    }
    if (err)
      wasmtime_error_delete(err);
    require(status == 0,
            "application exited with status " + std::to_string(status));
    frame = frame == INT_MAX ? 0 : frame + 1;
  }
};

int key(int vk) {
  if (vk >= 65 && vk <= 90)
    return vk + 32;
  if (vk >= VK_LEFT && vk <= VK_DOWN)
    return 0xff51 + vk - VK_LEFT;
  if (vk == VK_ESCAPE)
    return 0xff1b;
  if (vk == VK_RETURN)
    return 0xff0d;
  return vk;
}
LRESULT CALLBACK events(HWND win, UINT msg, WPARAM wp, LPARAM lp) {
  auto app = (Engine *)GetWindowLongPtrW(win, GWLP_USERDATA);
  if (app) {
    switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      auto dc = BeginPaint(win, &ps);
      BitBlt(dc, 0, 0, app->w, app->h, app->canvas, 0, 0, SRCCOPY);
      EndPaint(win, &ps);
      return 0;
    }
    case WM_MOUSEMOVE:
      app->mx = (short)LOWORD(lp);
      app->my = (short)HIWORD(lp);
      return 0;
    case WM_LBUTTONDOWN:
      app->down = true;
      SetCapture(win);
      return 0;
    case WM_LBUTTONUP:
      app->down = false;
      ReleaseCapture();
      return 0;
    case WM_KEYDOWN:
      app->keys.insert(key((int)wp));
      return 0;
    case WM_KEYUP:
      app->keys.erase(key((int)wp));
      return 0;
    case WM_KILLFOCUS:
      app->keys.clear();
      app->down = false;
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    }
  }
  return DefWindowProcW(win, msg, wp, lp);
}
void window(Engine &app, S title, bool test) {
  SetProcessDPIAware();
  WNDCLASSW wc{};
  wc.lpfnWndProc = events;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"Nuxe";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  require(RegisterClassW(&wc), "window registration failed");
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT r{0, 0, app.w, app.h};
  AdjustWindowRect(&r, style, false);
  HWND win =
      CreateWindowW(wc.lpszClassName, path(title).c_str(), style, CW_USEDEFAULT,
                    CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr,
                    nullptr, wc.hInstance, nullptr);
  require(win, "cannot create window");
  auto dc = GetDC(win);
  app.canvas = CreateCompatibleDC(dc);
  auto bitmap = CreateCompatibleBitmap(dc, app.w, app.h);
  ReleaseDC(win, dc);
  auto font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0,
                          0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  require(app.canvas && bitmap && font, "cannot create drawing surface");
  SelectObject(app.canvas, bitmap);
  SelectObject(app.canvas, font);
  SelectObject(app.canvas, GetStockObject(NULL_PEN));
  SelectObject(app.canvas, GetStockObject(DC_BRUSH));
  SetBkMode(app.canvas, TRANSPARENT);
  SetWindowLongPtrW(win, GWLP_USERDATA, (LONG_PTR)&app);
  auto render = [&]() {
    PatBlt(app.canvas, 0, 0, app.w, app.h, WHITENESS);
    app.tick();
    InvalidateRect(win, nullptr, false);
  };
  render();
  if (test) {
#ifdef NUX_TEST_FACET
#include "test-facet.inc"
#endif
    require(app.again && app.draws >= 10 &&
                GetPixel(app.canvas, 0, 0) == RGB(16, 24, 39),
            "orbit frame mismatch");
    SendMessageW(win, WM_MOUSEMOVE, 0, MAKELPARAM(40, 360));
    SendMessageW(win, WM_LBUTTONDOWN, 0, 0);
    render();
    require(app.state[0] == 1, "pause failed");
    SendMessageW(win, WM_LBUTTONUP, 0, 0);
    render();
    require(app.state[0] == 2, "resume failed");
    DestroyWindow(win);
    std::cout << "Win32 rendering and input passed\n";
  } else {
    ShowWindow(win, SW_SHOW);
    if (app.again)
      require(SetTimer(win, 1, 16, nullptr), "timer unavailable");
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      if (msg.message == WM_TIMER) {
        render();
        if (!app.again)
          KillTimer(win, 1);
      } else {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
      }
    }
  }
  DeleteDC(app.canvas);
  DeleteObject(bitmap);
  DeleteObject(font);
}
int wmain(int argc, wchar_t **argv) try {
  require(argc == 2 || argc == 3,
          "usage: nuxe app.nuxe [--inspect|--headless]");
  S flag = argc == 3 ? utf(argv[2]) : "";
  require(flag == "" || flag == "--inspect" || flag == "--headless" ||
              flag == "--render-test",
          "invalid option");
  auto b = unpack(read(argv[1]));
  if (flag == "--inspect") {
    std::cout << b.meta.dump() << "\n";
    return 0;
  }
  _setmode(_fileno(stdout), _O_BINARY);
  Engine app(b);
  if (b.meta["mode"] == "window" && flag != "--headless")
    window(app, b.meta["name"], flag == "--render-test");
  else
    app.tick();
  return 0;
} catch (const std::exception &e) {
  std::cerr << "nuxe: " << e.what() << "\n";
  return 1;
}

