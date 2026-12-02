/* nexiloop DirectX sample (spec §6.17 gate): a spinning, lit cube through Direct3D 11 + DXGI, with HLSL
 * compiled at run time by d3dcompiler_47. Under Wine it runs on wined3d (OpenGL) or DXVK (Vulkan).
 * Build: x86_64-w64-mingw32-gcc -O2 -mwindows d3d11-cube.c -ld3d11 -ldxgi -ld3dcompiler_47 -luuid -lgdi32 */
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdio.h>

static const char *shader =
"cbuffer C : register(b0) { float4x4 mvp; float4x4 model; float4 tint; };\n"
"struct VI { float3 p : POSITION; float3 n : NORMAL; float3 c : COLOR; };\n"
"struct VO { float4 p : SV_POSITION; float3 n : NORMAL; float3 c : COLOR; };\n"
"VO vs(VI i) { VO o; o.p = mul(mvp, float4(i.p, 1)); o.n = mul((float3x3)model, i.n); o.c = i.c; return o; }\n"
"float4 ps(VO i) : SV_TARGET { float3 l = normalize(float3(0.4, 0.7, -0.6));\n"
"  float d = 0.35 + 0.65 * saturate(dot(normalize(i.n), l)); return float4(i.c * d * tint.rgb, 1); }\n";

typedef struct { float p[3], n[3], c[3]; } Vertex;
typedef struct { float mvp[16], model[16], tint[4]; } Constants;

static void mul4(float *r, const float *a, const float *b) { /* row-major r = a*b */
    float t[16];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        t[i*4+j] = 0; for (int k = 0; k < 4; k++) t[i*4+j] += a[i*4+k] * b[k*4+j];
    }
    memcpy(r, t, sizeof t);
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_DESTROY || (m == WM_KEYDOWN && wp == VK_ESCAPE)) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}

static void fail(const char *what, HRESULT hr) {
    char msg[256]; snprintf(msg, sizeof msg, "%s failed: 0x%08lx", what, (unsigned long)hr);
    MessageBoxA(NULL, msg, "D3D11 Cube", MB_ICONERROR); ExitProcess(1);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd;
    WNDCLASSW wc = {0}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"nexiloopD3D11";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1));
    RegisterClassW(&wc);
    RECT r = {0, 0, 960, 600}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    HWND win = CreateWindowW(L"nexiloopD3D11", L"D3D11 Cube \x2014 nexiloop DirectX sample", WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    ShowWindow(win, show);

    DXGI_SWAP_CHAIN_DESC sd = {0};
    sd.BufferCount = 2; sd.BufferDesc.Width = 960; sd.BufferDesc.Height = 600;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = win; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    IDXGISwapChain *chain; ID3D11Device *dev; ID3D11DeviceContext *ctx; D3D_FEATURE_LEVEL level;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION,
                                               &sd, &chain, &dev, &level, &ctx);
    if (FAILED(hr)) fail("D3D11CreateDeviceAndSwapChain", hr);

    ID3D11Texture2D *back; IDXGISwapChain_GetBuffer(chain, 0, &IID_ID3D11Texture2D, (void **)&back);
    ID3D11RenderTargetView *rtv; ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)back, NULL, &rtv);
    D3D11_TEXTURE2D_DESC dd = {960, 600, 1, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, 0};
    ID3D11Texture2D *depth; ID3D11Device_CreateTexture2D(dev, &dd, NULL, &depth);
    ID3D11DepthStencilView *dsv; ID3D11Device_CreateDepthStencilView(dev, (ID3D11Resource *)depth, NULL, &dsv);

    ID3DBlob *vsb, *psb, *err;
    if (FAILED(hr = D3DCompile(shader, strlen(shader), "cube", NULL, NULL, "vs", "vs_4_0", 0, 0, &vsb, &err))) fail("D3DCompile vs", hr);
    if (FAILED(hr = D3DCompile(shader, strlen(shader), "cube", NULL, NULL, "ps", "ps_4_0", 0, 0, &psb, &err))) fail("D3DCompile ps", hr);
    ID3D11VertexShader *vs; ID3D11PixelShader *ps;
    ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &vs);
    ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &ps);
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    ID3D11InputLayout *il;
    ID3D11Device_CreateInputLayout(dev, layout, 3, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), &il);

    /* 6 faces x 4 vertices, nexiloop sunset colours */
    static const float faces[6][3] = {{0,0,-1},{0,0,1},{-1,0,0},{1,0,0},{0,-1,0},{0,1,0}};
    static const float colors[6][3] = {{1,.45f,.30f},{.98f,.75f,.35f},{.35f,.55f,1},{.62f,.42f,1},{.25f,.85f,.75f},{1,.4f,.65f}};
    Vertex v[24]; WORD idx[36];
    for (int f = 0; f < 6; f++) {
        const float *n = faces[f]; float u[3], w[3];
        int a = n[0] != 0 ? 1 : 0; /* pick two axes orthogonal to n */
        int b = n[2] != 0 ? 1 : 2; if (a == b) b = 0;
        if (n[1] != 0) { a = 0; b = 2; }
        for (int k = 0; k < 4; k++) {
            float s = (k == 1 || k == 2) ? 1 : -1, t = (k >= 2) ? 1 : -1;
            float *p = v[f*4+k].p; memset(u, 0, sizeof u); memset(w, 0, sizeof w);
            for (int c = 0; c < 3; c++) p[c] = n[c];
            p[a] = s; p[b] = t;
            memcpy(v[f*4+k].n, n, sizeof(float)*3); memcpy(v[f*4+k].c, colors[f], sizeof(float)*3);
        }
        WORD q[6] = {0,1,2,0,2,3};
        for (int k = 0; k < 6; k++) idx[f*6+k] = f*4 + q[k];
    }
    D3D11_BUFFER_DESC bd = {sizeof v, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0};
    D3D11_SUBRESOURCE_DATA init = {v, 0, 0}; ID3D11Buffer *vb; ID3D11Device_CreateBuffer(dev, &bd, &init, &vb);
    D3D11_BUFFER_DESC ib = {sizeof idx, D3D11_USAGE_DEFAULT, D3D11_BIND_INDEX_BUFFER, 0, 0, 0};
    D3D11_SUBRESOURCE_DATA iinit = {idx, 0, 0}; ID3D11Buffer *ibuf; ID3D11Device_CreateBuffer(dev, &ib, &iinit, &ibuf);
    D3D11_BUFFER_DESC cbd = {sizeof(Constants), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    ID3D11Buffer *cb; ID3D11Device_CreateBuffer(dev, &cbd, NULL, &cb);
    D3D11_RASTERIZER_DESC rd = {D3D11_FILL_SOLID, D3D11_CULL_NONE, FALSE, 0, 0, 0, TRUE, FALSE, FALSE, FALSE};
    ID3D11RasterizerState *rs; ID3D11Device_CreateRasterizerState(dev, &rd, &rs);

    DWORD start = GetTickCount(); MSG msg = {0};
    while (msg.message != WM_QUIT) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); continue; }
        float t = (GetTickCount() - start) / 1000.0f;
        float cy = cosf(t*0.9f), sy = sinf(t*0.9f), cx = cosf(t*0.6f), sx = sinf(t*0.6f);
        float ry[16] = {cy,0,sy,0, 0,1,0,0, -sy,0,cy,0, 0,0,0,1};
        float rx[16] = {1,0,0,0, 0,cx,-sx,0, 0,sx,cx,0, 0,0,0,1};
        float model[16]; mul4(model, rx, ry);
        float view[16] = {1,0,0,0, 0,1,0,0, 0,0,1,5, 0,0,0,1};
        float fy = 1.0f / tanf(0.5f), asp = 960.0f/600.0f, zn = 0.1f, zf = 100;
        float proj[16] = {fy/asp,0,0,0, 0,fy,0,0, 0,0,zf/(zf-zn),-zn*zf/(zf-zn), 0,0,1,0};
        Constants c; float vm[16]; mul4(vm, view, model); mul4(c.mvp, proj, vm);
        /* HLSL cbuffers are column-major by default: upload transposes */
        float tr[16], tm[16]; for (int i=0;i<4;i++) for (int j=0;j<4;j++) { tr[j*4+i] = c.mvp[i*4+j]; tm[j*4+i] = model[i*4+j]; }
        memcpy(c.mvp, tr, sizeof tr); memcpy(c.model, tm, sizeof tm);
        c.tint[0] = c.tint[1] = c.tint[2] = c.tint[3] = 1;
        ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb, 0, NULL, &c, 0, 0);
        float bg[4] = {0.07f + 0.03f*sinf(t*0.5f), 0.09f, 0.16f, 1};
        ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, bg);
        ID3D11DeviceContext_ClearDepthStencilView(ctx, dsv, D3D11_CLEAR_DEPTH, 1, 0);
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, dsv);
        D3D11_VIEWPORT vp = {0, 0, 960, 600, 0, 1}; ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
        ID3D11DeviceContext_RSSetState(ctx, rs);
        UINT stride = sizeof(Vertex), off = 0;
        ID3D11DeviceContext_IASetVertexBuffers(ctx, 0, 1, &vb, &stride, &off);
        ID3D11DeviceContext_IASetIndexBuffer(ctx, ibuf, DXGI_FORMAT_R16_UINT, 0);
        ID3D11DeviceContext_IASetInputLayout(ctx, il);
        ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_VSSetShader(ctx, vs, NULL, 0); ID3D11DeviceContext_VSSetConstantBuffers(ctx, 0, 1, &cb);
        ID3D11DeviceContext_PSSetShader(ctx, ps, NULL, 0);
        ID3D11DeviceContext_DrawIndexed(ctx, 36, 0, 0);
        IDXGISwapChain_Present(chain, 1, 0);
    }
    return 0;
}
