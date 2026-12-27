// Shader patterns (NOTES.md M11): the pure text part against vanilla-shaped shader files.
// Optional: shader_patterns_test <game gfx/FX folder> also patches the real files and checks the shape.
#include <stdio.h>
#include <windows.h>

#include <d3d11.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

#include "../src/shader_patterns.h"
#include "../src/stripe_snap.h"

#pragma comment(lib, "d3d11.lib")

using namespace ShaderPatterns;

static int g_checks = 0, g_failed = 0;
static void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) {
        ++g_failed;
        printf("FAIL: %s\n", what);
    }
}
static size_t Count(const std::string& s, const std::string& sub) {
    size_t n = 0;
    for (size_t at = s.find(sub); at != std::string::npos; at = s.find(sub, at + 1)) ++n;
    return n;
}
static bool ReadFile(const std::string& path, std::string* out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    *out = ss.str();
    return true;
}

static const char kFxh[] =
    "ConstantBuffer( 0, 0 )\n{\n\tfloat vGlobalTime;\n};\n\nCode\n[[\n\tfloat x;\n]]\n\n"
    "PixelShader = \n{\n\tCode\n\t[[\n"
    "\tvoid secondary_color_mask( inout float3 vColor, float3 vNormal, float2 vUV, in sampler2D TexMaskSampler, inout float vBloomAlpha )\n"
    "\t{\n\t\tvColor = vColor;\n\t}\n"
    "\tvoid dominance_fx_apply() {}\n"
    "\t]]\n}\n";

static const char kBorder[] =
    "Includes = {\n\t\"standardfuncsgfx.fxh\"\n}\n"
    "VertexShader =\n{\n\tMainCode VertexShader\n\t[[\n"
    "\t\tVS_OUTPUT_BORDER main( const VS_INPUT_BORDER VertexIn )\n\t\t{\n\t\t\treturn VertexOut;\n\t\t}\n\t]]\n}\n"
    "PixelShader =\n{\n\tMainCode PixelShader\n\t[[\n"
    "\t\tfloat4 main( VS_OUTPUT_BORDER Input ) : PDX_COLOR\n\t\t{\n\t\t\treturn float4( 1, 1, 1, 1 );\n\t\t}\n\t]]\n}\n"
    "Effect border\n{\n\tVertexShader = \"VertexShader\"\n\tPixelShader = \"PixelShader\"\n}\n";

static void CheckFill(const std::string& out, size_t patterns, const char* what) {
    std::string w = what;
    Check(!out.empty(), (w + ": patched").c_str());
    Check(Count(out, "void secondary_color_mask(") == 1, (w + ": one new secondary_color_mask").c_str());
    Check(Count(out, "void HL_vanilla_secondary_color_mask(") == 1, (w + ": vanilla renamed once").c_str());
    Check(out.find("HL_vanilla_secondary_color_mask(") < out.find("void secondary_color_mask("),
          (w + ": vanilla before the new one").c_str());
    size_t lastClose = out.rfind("]]");
    Check(out.find("HL_FillDispatch") < lastClose && out.find("void secondary_color_mask(") < lastClose,
          (w + ": added code inside the last code block").c_str());
    Check(Count(out, "[[") == Count(out, "]]"), (w + ": blocks balanced").c_str());
    Check(out.find("nK > " + std::to_string(patterns) + " && nK <= " + std::to_string(patterns * 2) + " )") != std::string::npos, (w + ": high quality ids").c_str());
    Check(out.find("nK <= " + std::to_string(patterns) + " )") != std::string::npos, (w + ": dispatcher bound").c_str());
}

static void CheckBorder(const std::string& out, const char* what) {
    std::string w = what;
    Check(!out.empty(), (w + ": patched").c_str());
    Check(Count(out, "float4 HL_VanillaBorderMain( VS_OUTPUT_BORDER Input )") == 1, (w + ": vanilla pixel main renamed").c_str());
    Check(Count(out, "float4 main( VS_OUTPUT_BORDER Input ) : PDX_COLOR") == 1, (w + ": one new pixel main").c_str());
    Check(out.find("VS_OUTPUT_BORDER main( const VS_INPUT_BORDER VertexIn )") != std::string::npos,
          (w + ": vertex main untouched").c_str());
    size_t effect = out.find("Effect border");
    Check(effect == std::string::npos || out.find("HL_LineDispatch") < effect, (w + ": added code before the Effect").c_str());
    Check(Count(out, "[[") == Count(out, "]]"), (w + ": blocks balanced").c_str());
}

// Developer aid: shader_patterns_test --splice <fill|line> <game shader cache .scache> <out.hlsl> [<pattern.hlsl> ...]
// applies the patch with every built-in of that kind plus the given files (name = file name) to one of
// the game's cached, fully assembled shader sources, so the result can be compiled with fxc (ps_5_0,
// entry main) before trying it in game. Use a cache entry from an unpatched run (no HL_vanilla in it).
static int Splice(int argc, char** argv) {
    std::string kind = argv[2], src;
    if (!ReadFile(argv[3], &src)) return printf("cannot read %s\n", argv[3]), 2;
    Kind k = kind == "fill" ? Kind::Fill : Kind::Line;
    std::vector<Pattern> p = Builtins(k);
    for (int i = 5; i < argc; ++i) {
        std::string code, path = argv[i];
        if (!ReadFile(path, &code)) return printf("cannot read %s\n", argv[i]), 2;
        size_t slash = path.find_last_of("/\\"), dot = path.rfind('.');
        std::vector<Var> vars;
        std::string why;
        if (!ParseVariables(code, &vars, &why)) return printf("%s: %s\n", argv[i], why.c_str()), 2;
        p.push_back({path.substr(slash + 1, dot - slash - 1), code, path, vars});
    }
    std::string out;
    if (k == Kind::Fill) {
        // In the game the .fxh's code comes before the shader's own: splice in front of its main.
        size_t mainAt = src.rfind(" main(");
        mainAt = mainAt == std::string::npos ? src.size() : src.rfind('\n', mainAt);
        std::string head = src.substr(0, mainAt), tail = src.substr(mainAt);
        out = PatchFillShader("PixelShader = { Code [[\n" + head + "\n]] }", p);
        if (out.empty()) return printf("not patched\n"), 1;
        out = out.substr(out.find("[[\n") + 3);
        out = out.substr(0, out.rfind("]]")) + tail;
    } else {
        out = PatchLineShader(src + "\n]]", p);
        if (out.empty()) return printf("not patched\n"), 1;
        out = out.substr(0, out.rfind("]]"));
    }
    std::ofstream(argv[4], std::ios::binary) << out;
    return 0;
}
// HL_EdgeDistance run for real (NOTES.md M17), on Windows' software renderer: a half-size mask holding one
// marked rectangle, asked for the distance at many points. False if there is no compiler or device.
static bool RunEdgeDistance(const std::vector<float>& uv, const std::string& expression, int width, int height, const RECT& box, std::vector<float>* out, int id = 1) {
    HMODULE m = LoadLibraryW(L"d3dcompiler_47.dll");
    auto compile = m ? (pD3DCompile)GetProcAddress(m, "D3DCompile") : nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    if (!compile || FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) return false;
    // The game's own way in as well: secondary_color_mask as the game's file gets it.
    const std::string kStub = "void secondary_color_mask( inout float3 vColor, float3 vNormal, float2 vUV, in sampler2D TexMaskSampler, inout float vBloomAlpha )\n"
                              "{ float4 m = tex2D( TexMaskSampler, vUV ); vColor = lerp( vColor, m.rgb, CalculateOccupationMask( vUV ) * m.a ); }\n]]\n";
    std::string src = CheckSourceFill({});
    src = src.substr(0, src.find("\tstatic bool HL_Smooth"));
    std::string patched = PatchFillShader(kStub, Builtins(Kind::Fill));
    src += "#undef tex2D\n#define tex2D(samp,uv) samp._Texture.SampleLevel(samp._Sampler, uv, 0)\n" + patched.substr(0, patched.rfind("]]")) +
           "float HL_Whole( float2 vAt ) { float3 c = 0; float b = 0; secondary_color_mask( c, float3( 0, 1, 0 ), vAt, HL_CheckMask, b ); return c.r; }\n"
                      "float HL_Exact( float2 vAt, float m ) { HL_Smooth = true; return HL_EdgeDistance( HL_CheckMask, vAt, m ); }\n"
                      "StructuredBuffer<float2> HL_In : register(t1); RWStructuredBuffer<float> HL_Out : register(u0);\n"
                      "[numthreads(1,1,1)] void cs( uint3 id : SV_DispatchThreadID ) { float2 vAt = HL_In[id.x]; HL_Out[id.x] = " +
                      expression + "; }\n";
    ID3DBlob *code = nullptr, *messages = nullptr;
    if (FAILED(compile(src.data(), src.size(), "edge", nullptr, nullptr, "cs", "cs_5_0", 0, 0, &code, &messages))) {
        if (messages) printf("    %s\n", (const char*)messages->GetBufferPointer());
        return true;  // *out stays empty: the check fails
    }
    std::vector<unsigned> texels((size_t)width * height, 0);
    for (int y = box.top; y < box.bottom; ++y)
        for (int x = box.left; x < box.right; ++x) texels[(size_t)y * width + x] = FillTexel(id, 1, 1, 1, 1);
    UINT n = (UINT)uv.size() / 2;
    ID3D11ComputeShader* cs = nullptr;
    ID3D11Texture2D* tex = nullptr;
    ID3D11Buffer *in = nullptr, *res = nullptr, *read = nullptr;
    ID3D11ShaderResourceView* srv[2] = {};
    ID3D11UnorderedAccessView* uav = nullptr;
    D3D11_TEXTURE2D_DESC td = {(UINT)width, (UINT)height, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    D3D11_SUBRESOURCE_DATA td0 = {texels.data(), (UINT)width * 4, 0}, in0 = {uv.data(), 0, 0};
    D3D11_BUFFER_DESC ib = {n * 8, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, 8};
    D3D11_BUFFER_DESC ob = {n * 4, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, 4};
    D3D11_BUFFER_DESC rb = {n * 4, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0};
    if (FAILED(dev->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &cs)) || FAILED(dev->CreateTexture2D(&td, &td0, &tex)) ||
        FAILED(dev->CreateBuffer(&ib, &in0, &in)) || FAILED(dev->CreateBuffer(&ob, nullptr, &res)) || FAILED(dev->CreateBuffer(&rb, nullptr, &read)) ||
        FAILED(dev->CreateShaderResourceView(tex, nullptr, &srv[0])) || FAILED(dev->CreateShaderResourceView(in, nullptr, &srv[1])) ||
        FAILED(dev->CreateUnorderedAccessView(res, nullptr, &uav)))
        return false;
    ctx->CSSetShader(cs, nullptr, 0);
    ctx->CSSetShaderResources(0, 2, srv);
    ctx->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
    ctx->Dispatch(n, 1, 1);
    ctx->CopyResource(read, res);
    D3D11_MAPPED_SUBRESOURCE map;
    if (FAILED(ctx->Map(read, 0, D3D11_MAP_READ, 0, &map))) return false;
    out->assign((const float*)map.pData, (const float*)map.pData + n);
    return true;  // a test process: the objects go with it
}

int main(int argc, char** argv) {
    if (argc >= 5 && std::string(argv[1]) == "--splice") return Splice(argc, argv);
    Check(ValidName("matrix_rain") && ValidName("A1_b") && !ValidName("") && !ValidName("a-b") && !ValidName("a b"),
          "ValidName");
    Check(FillAlpha(1) == 254 && FillAlpha(32) == 223, "fill id code");
    Check(LineAlpha(3, 0.0f) == 5.0f && LineAlpha(3, 1.0f) > 5.89f && LineAlpha(3, 1.0f) < 5.91f && LineAlpha(1, 2.0f) == LineAlpha(1, 1.0f), "line code");
    {
        unsigned t = FillTexel(2, 1.0f, 0.5f, 0.0f, 1.0f);  // red 255, green 128, blue 0, alpha 63
        unsigned B = t & 255, G = t >> 8 & 255, R = t >> 16 & 255, A = t >> 24;
        Check(A == 253 && (R & 3) == 3 && (G & 3) == 3 && (B & 3) == 3 && (R & ~3u) == 252 && (G & ~3u) == 128 && B == 3, "fill texel, alpha 1");
        unsigned h = FillTexel(1, 0.0f, 0.0f, 0.0f, 0.5f);  // 0.5 * 63 = 31.5 -> 32 = 10 00 00
        Check((h >> 16 & 3) == 2 && (h >> 8 & 3) == 0 && (h & 3) == 0, "fill texel, alpha 0.5");
    }

    // --- The stripe image's blocks on an area's edge (NOTES.md M16) ---------------------------------
    {
        const uint32_t A = FillTexel(5, 0.1f, 0.8f, 0.2f, 1.0f), B = FillTexel(3, 0.9f, 0.1f, 0.1f, 1.0f);
        const uint32_t G = 0xFF102030u, O = 0;  // the game's own stripes, nothing
        const int W = 8, H = 4, lo = 255 - 7;
        const uint32_t painted[W * H] = {A, A, A, O, O, O, G, O,  //
                                         A, A, O, O, O, O, G, G,  //
                                         A, B, G, A, B, O, O, O,  //
                                         A, B, G, G, A, A, O, O};
        std::vector<uint32_t> img(painted, painted + W * H);
        std::vector<StripeSnap::Block> blocks;
        StripeSnap::Find(img.data(), W, H, lo, &blocks);
        StripeSnap::Write(img.data(), W, blocks);
        auto block = [&](int x, int y, uint32_t v) { return img[y * W + x] == v && img[y * W + x + 1] == v && img[(y + 1) * W + x] == v && img[(y + 1) * W + x + 1] == v; };
        Check(blocks.size() == 4, "stripe blocks: only mixed blocks with an id");
        Check(block(0, 0, A) && block(2, 0, A), "stripe blocks: inside unchanged, one id pixel takes the block");
        Check(img[6] == G && img[7] == O && img[W + 6] == G && img[W + 7] == G, "stripe blocks: the game's own stripes untouched");
        Check(block(0, 2, A) && block(2, 2, A) && block(4, 2, A), "stripe blocks: two areas, the game's stripes next to one, majority");
        Check(block(6, 2, O), "stripe blocks: empty unchanged");
        // Every halved texel (the 2 x 2 average) is now an exact id, or holds no id at all.
        bool exact = true;
        for (int y = 0; y < H; y += 2)
            for (int x = 0; x < W; x += 2) {
                bool id = false;
                for (int k = 0; k < 4; ++k) {
                    int a = (int)(img[(y + k / 2) * W + x + k % 2] >> 24);
                    id = id || (a >= lo && a <= 254);
                }
                exact = exact && (!id || block(x, y, img[y * W + x]));
            }
        Check(exact, "stripe blocks: ids survive the halving");
        // The game paints a neighbour again: the blocks known from the full paint put it right.
        img[3] = G;
        StripeSnap::Write(img.data(), W, blocks);
        Check(block(2, 0, A), "stripe blocks: restored after a province paint");
    }

    std::vector<Pattern> two = {{"alpha", "\tfloat3 HL_Fill_alpha( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vMask.rgb; }\n", "t"},
                                {"beta", "\tfloat3 HL_Fill_beta( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vColor; }\n", "t"}};
    Check(PatchFillShader(kFxh, {}).empty(), "fill: no patterns, no patch");
    std::string fill = PatchFillShader(kFxh, two);
    CheckFill(fill, 2, "fill");
    Check(fill.find("else if ( nId == 2 )") != std::string::npos && fill.find("vHlOut = HL_Fill_beta( vColor, vUV, vMask, Mask );") != std::string::npos, "fill: second pattern dispatched");
    Check(fill.find("float HL_EdgeDistance(") < fill.find("HL_Fill_alpha("), "fill: edge helper before the patterns");
    Check(Builtins(Kind::Line).size() == 3 && Builtins(Kind::Fill).size() == 4, "built-ins");
    {
        std::vector<Var> v;
        std::string why;
        Check(ParseVariables("float x;", &v, &why) && v.empty(), "variables: none");
        Check(ParseVariables("\t// hoi4_loader_variables: speed 0 10 4, red 0 1 1 , reach 4 36\nfloat x;", &v, &why) && v.size() == 3 &&
                  v[0].name == "speed" && v[0].max == 10.0f && v[0].def == 4.0f && v[2].name == "reach" && v[2].def == 4.0f,
              "variables: parsed, default = min when left out");
        Check(ParseVariables("// hoi4_loader_variables: a 0 1 5", &v, &why) && v[0].def == 1.0f, "variables: default clamped");
        Check(!ParseVariables("// hoi4_loader_variables: speed 0", &v, &why), "variables: missing max refused");
        Check(!ParseVariables("// hoi4_loader_variables: Speed 0 1", &v, &why), "variables: uppercase refused");
        Check(!ParseVariables("// hoi4_loader_variables: vUV 0 1", &v, &why) && !ParseVariables("// hoi4_loader_variables: max 0 1", &v, &why),
              "variables: shader words refused");
        Check(!ParseVariables("// hoi4_loader_variables: a 1 1", &v, &why), "variables: empty range refused");
        Check(!ParseVariables("// hoi4_loader_variables: a 0 1, a 0 2", &v, &why), "variables: duplicate refused");
        Check(!ParseVariables("// hoi4_loader_variables: a 0 1, b 0 1, c 0 1, d 0 1, e 0 1", &v, &why), "variables: more than 4 refused");
        std::vector<Pattern> withVars = {{"fx", "\tfloat3 HL_Fill_fx( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vColor * speed; }\n", "t", {{"speed", 0.0f, 10.0f, 4.0f}}}};
        std::string out = PatchFillShader(kFxh, withVars);
        Check(out.find("static float HL_VF_fx_speed = 4.0;") != std::string::npos && out.find("#define speed HL_VF_fx_speed") != std::string::npos &&
                  out.find("#undef speed") != std::string::npos && out.find("HL_VF_fx_speed = 0.0 + vValues.r * 10.0;") != std::string::npos,
              "variables: fill emission");
        std::vector<Pattern> lineVars = {{"lx", "\t\tfloat4 HL_Line_lx( float4 vColor, float3 vAreaColor, float2 vUV, float3 vPos ) { return vColor; }\n", "t",
                                          {{"a", 0.0f, 1.0f, 0.0f}, {"b", 0.0f, 1.0f, 0.0f}, {"c", 0.0f, 1.0f, 0.0f}, {"d", 2.0f, 4.0f, 2.0f}}}};
        std::string lo = PatchLineShader(kBorder, lineVars);
        Check(lo.find("HL_VL_lx_a = vAreaColor.r;") != std::string::npos && lo.find("HL_VL_lx_d = 2.0 + HL_LineAlpha * 2.0;") != std::string::npos,
              "variables: line emission (3 raw, 4th scaled)");
    }
    for (Kind k : {Kind::Line, Kind::Fill})
        for (const Pattern& p : Builtins(k)) {
            Check(ValidName(p.name) && p.code.find("[[") == std::string::npos && p.code.find("]]") == std::string::npos, "built-in shape");
            Check(p.code.find(std::string(k == Kind::Line ? "HL_Line_" : "HL_Fill_") + p.name + "(") != std::string::npos, "built-in function name");
        }
    Check(PatchFillShader("PixelShader = { Code [[ void other() {} ]] }", two).empty(), "fill: unexpected shape, no patch");

    std::vector<Pattern> one = {{"ants", "\t\tfloat4 HL_Line_ants( float4 vColor, float3 vAreaColor, float2 vUV, float3 vPos ) { return vColor; }\n", "t"}};
    Check(PatchLineShader(kBorder, {}).empty(), "border: no patterns, no patch");
    std::string border = PatchLineShader(kBorder, one);
    CheckBorder(border, "border");
    Check(PatchLineShader("PixelShader = { MainCode PixelShader [[ float4 main() { } ]] }", one).empty(),
          "border: unexpected shape, no patch");

    // --- Not usable (failed the compile check): no code, no dispatch case; the ids stay -----------
    {
        std::vector<Pattern> mixed = two;
        mixed[0].usable = false;
        std::string out = PatchFillShader(kFxh, mixed);
        Check(out.find("HL_Fill_alpha(") == std::string::npos && out.find("if ( nId == 2 )") != std::string::npos &&
                  out.find("if ( nId == 1 )") == std::string::npos && out.find("nK <= 2") != std::string::npos,
              "fill: an unusable pattern is left out, the others keep their ids");
        std::vector<Pattern> lines = one;
        lines[0].usable = false;
        Check(PatchLineShader(kBorder, lines).find("HL_Line_ants(") == std::string::npos, "border: an unusable pattern is left out");
    }

    // --- The compile check (NOTES.md M15) ----------------------------------------------------------
    {
        std::string src = CheckSourceBorder(two, one);
        Check(src.find("HL_Fill_beta( float3( vHlUV, 0.5f )") != std::string::npos && src.find("HL_Line_ants(") != std::string::npos &&
                  src.find("float4 main(") != std::string::npos && src.find("BORDER_TILE") != std::string::npos,
              "check source: every pattern called from main");
        Check(CheckSourceFill(two).find("BORDER_TILE") == std::string::npos, "check source: fills do not see BORDER_TILE");
        std::string errors;
        bool available = false;
        bool builtinsOk = CompileCheck(CheckSourceFill(Builtins(Kind::Fill)), &errors, &available);
        if (!available) {
            printf("  note: no d3dcompiler_47.dll here; the compile checks are skipped\n");
        } else {
            Check(builtinsOk, "compile check: built-in fills");
            if (!builtinsOk) printf("    %s\n", errors.c_str());
            Check(CompileCheck(CheckSourceBorder(Builtins(Kind::Fill), Builtins(Kind::Line)), &errors, &available),
                  "compile check: built-in fills and lines together");
            std::vector<Pattern> broken = Builtins(Kind::Fill);
            broken.push_back({"broken", "\tfloat3 HL_Fill_broken( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vColor * nope; }\n", "t"});
            Check(!CompileCheck(CheckSourceFill(broken), &errors, &available) && errors.find("nope") != std::string::npos,
                  "compile check: an undeclared name fails, the error names it");
            std::vector<Pattern> border = {{"edge", "\tfloat3 HL_Fill_edge( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vColor * BORDER_TILE; }\n", "t"}};
            Check(!CompileCheck(CheckSourceFill(border), &errors, &available), "compile check: a fill using BORDER_TILE fails");
            std::vector<Pattern> f1 = {{"a", "\tfloat HL_Twice( float x ) { return 2 * x; }\n\tfloat3 HL_Fill_a( float3 vColor, float2 vUV, float4 vMask, in sampler2D Mask ) { return vColor * HL_Twice( 1 ); }\n", "t"}};
            std::vector<Pattern> l1 = {{"b", "\tfloat HL_Twice( float x ) { return 2 * x; }\n\tfloat4 HL_Line_b( float4 vColor, float3 vAreaColor, float2 vUV, float3 vPos ) { return vColor * HL_Twice( 1 ); }\n", "t"}};
            Check(CompileCheck(CheckSourceFill(f1), &errors, &available) && !CompileCheck(CheckSourceBorder(f1, l1), &errors, &available),
                  "compile check: a helper name used by a fill and a line fails together");
#ifdef HL_SRC_DIR
            // The test mod's shaders (the examples a modder starts from) pass.
            std::vector<Pattern> fills = Builtins(Kind::Fill), lns = Builtins(Kind::Line);
            for (const char* name : {"fire_edge", "inferno", "matrix_rain"}) {
                std::string code;
                if (!ReadFile(std::string(HL_SRC_DIR) + "/mod/hoi4_loader_test/gfx/FX/hoi4_loader_patterns/fill/" + name + ".hlsl", &code)) {
                    Check(false, "read a test mod fill shader");
                    continue;
                }
                std::vector<Var> v;
                std::string why;
                ParseVariables(code, &v, &why);
                fills.push_back({name, code, "test mod", v});
            }
            for (const char* name : {"dna_helix", "fire_line", "marching_ants"}) {
                std::string code;
                if (!ReadFile(std::string(HL_SRC_DIR) + "/mod/hoi4_loader_test/gfx/FX/hoi4_loader_patterns/line/" + name + ".hlsl", &code)) {
                    Check(false, "read a test mod line shader");
                    continue;
                }
                std::vector<Var> v;
                std::string why;
                ParseVariables(code, &v, &why);
                lns.push_back({name, code, "test mod", v});
            }
            bool fillOk = CompileCheck(CheckSourceFill(fills), &errors, &available);
            Check(fillOk, "compile check: the test mod's fills");
            if (!fillOk) printf("    %s\n", errors.c_str());
            bool borderOk = CompileCheck(CheckSourceBorder(fills, lns), &errors, &available);
            Check(borderOk, "compile check: the test mod's fills and lines together");
            if (!borderOk) printf("    %s\n", errors.c_str());
#endif
        }
    }

    {  // The packed values as the shader gets them back: the texture is read as sRGB (NOTES.md M17).
        auto linear = [](unsigned byte) { double c = byte / 255.0; return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
        std::string wrong = "0.0f";
        for (int c = 0; c < 64; ++c) {
            float v[4] = {c / 63.0f, (c * 7 % 64) / 63.0f, (c * 11 % 64) / 63.0f, (c * 5 % 64) / 63.0f};
            unsigned t = FillTexelN(1, v);
            char s[400];
            snprintf(s, sizeof s, "dot( step( 0.001f, abs( HL_DecodeMask( float4( %.9ff, %.9ff, %.9ff, 0.996f ) ) - float4( %.6ff, %.6ff, %.6ff, %.6ff ) ) ), 1.0f )",
                     linear(t >> 16 & 255), linear(t >> 8 & 255), linear(t & 255), v[0], v[1], v[2], v[3]);
            wrong += std::string(" + ") + s;
        }
        std::vector<float> uv = {0.5f, 0.5f}, got;
        if (RunEdgeDistance(uv, wrong, 16, 16, RECT{4, 4, 8, 8}, &got)) Check(got.size() == 1 && got[0] == 0.0f, "fill texel: all 64 steps read back exactly");
    }
    {  // Variables arrive as set, colour-named ones in linear light.
        std::vector<Pattern> vars = {{"v", "", "t"}};
        for (const char* n : {"red", "speed"}) {
            Var v;
            v.name = n;
            vars[0].vars.push_back(v);
        }
        std::string p = PatchFillShader(kFxh, vars);
        Check(p.find("HL_VF_v_red = 0.0 + HL_ByteToLinear( vValues.r.xxx ).x * 1.0;") != std::string::npos &&
                  p.find("HL_VF_v_speed = 0.0 + vValues.g * 1.0;") != std::string::npos,
              "fill variables: colours linear, others as set");
        Check(p.find("HL_Fill_v( vColor, vUV, vValues, Mask )") != std::string::npos, "fill variables: vMask holds them normalised");
    }

    // --- HL_EdgeDistance (NOTES.md M17) ------------------------------------------------------------
    for (int half : {2, 1}) {  // the game's half-size mask, and a map-sized one
        const int W = 5632 / half, H = 2048 / half;
        const RECT box = {200, 200, 300, 300};  // texels
        std::vector<float> uv, want, got;
        for (int i = 0; i < 400; ++i) {  // from the left edge inwards, a tenth of a texel each
            float x = 200.05f + i * 0.1f;
            uv.push_back(x / W), uv.push_back(250.5f / H);
            want.push_back(std::min(20.0f, (x - 200.0f) * half));
        }
        if (!RunEdgeDistance(uv, "HL_EdgeDistance( HL_CheckMask, vAt, 20.0f )", W, H, box, &got)) {
            printf("  note: no shader compiler or software device here; HL_EdgeDistance is not run\n");
            break;
        }
        float worst = got.size() == want.size() ? 0.0f : 1e9f, jump = 0.0f;
        for (size_t i = 0; i < got.size() && i < want.size(); ++i) {
            worst = std::max(worst, std::fabs(got[i] - want[i]));
            if (i) jump = std::max(jump, std::fabs(got[i] - got[i - 1]));
        }
        Check(worst < 0.1f, "edge distance: map pixels to the edge, up to the maximum");
        Check(jump < 0.25f, "edge distance: smooth, no steps");
        for (float reach : {3.0f, 12.0f, 40.0f}) {
            std::vector<float> other;
            RunEdgeDistance(uv, "HL_EdgeDistance( HL_CheckMask, vAt, " + std::to_string(reach) + "f )", W, H, box, &other);
            float off = other.size() == want.size() ? 0.0f : 1e9f;
            for (size_t i = 0; i < other.size() && i < want.size(); ++i) off = std::max(off, std::fabs(other[i] - std::min(reach, (200.05f + i * 0.1f - 200.0f) * half)));
            Check(off < 0.1f, "edge distance: other reaches");
            if (off >= 0.1f) printf("    size 1/%d reach %.0f: worst error %.2f\n", half, reach, off);
        }
        for (const char* name : {"band", "glow"}) {  // black ground, white area: how much of it shows
            std::vector<float> shown;
            RunEdgeDistance(uv, std::string("HL_Fill_") + name + "( float3( 0, 0, 0 ), vAt, float4( 1, 1, 1, 1 ), HL_CheckMask ).r", W, H, box, &shown);
            Check(shown.size() == uv.size() / 2 && shown[5] > 0.3f && shown[390] < 0.01f, "edge fills: strong at the edge, nothing far inside");
            std::vector<float> whole;
            RunEdgeDistance(uv, "HL_Whole( vAt )", W, H, box, &whole, 1 + (int)(name[0] == 'g'));
            Check(whole.size() == uv.size() / 2 && whole[8] > 0.3f && whole[390] < 0.01f, "edge fills: the same through secondary_color_mask");
        }
        if (worst >= 0.1f || jump >= 0.25f) printf("    size 1/%d: worst error %.2f, largest jump %.2f\n", half, worst, jump);
    }

    {  // In two dimensions, the exact nearest texel: inside and outside a rectangle, corners included.
        const int W = 2816, H = 1024;
        const RECT box = {200, 200, 230, 215};
        std::vector<float> uv, want, got;
        for (int i = 0; i < 3000; ++i) {
            float x = 190 + (i * 37 % 5000) * 0.01f, y = 190 + (i * 61 % 3500) * 0.01f;
            bool in = x >= 200 && x < 230 && y >= 200 && y < 215;
            float dx = std::max(std::max(200 - x, x - 230), 0.0f), dy = std::max(std::max(200 - y, y - 215), 0.0f);
            uv.push_back(x / W), uv.push_back(y / H);
            want.push_back(std::min(20.0f, 2 * (in ? std::min(std::min(x - 200, 230 - x), std::min(y - 200, 215 - y)) : std::sqrt(dx * dx + dy * dy))));
        }
        if (RunEdgeDistance(uv, "HL_Exact( vAt, 20.0f )", W, H, box, &got)) {
            float worst = got.size() == want.size() ? 0.0f : 1e9f;
            for (size_t i = 0; i < got.size() && i < want.size(); ++i) worst = std::max(worst, std::fabs(got[i] - want[i]));
            Check(worst < 0.1f, "edge distance, high quality: exact in every direction");
            if (worst >= 0.1f) printf("    worst error %.2f\n", worst);
        }
        // The contour (NOTES.md M18): the fill (id 3, solid: 0.45) reaches the straight edge, not beyond
        // it, and rounds the corner off.
        std::vector<float> at = {215.0f / W, 207.0f / H, 215.0f / W, 200.4f / H, 215.0f / W, 198.8f / H, 200.1f / W, 200.1f / H, 150.0f / W, 150.0f / H}, shown;
        // High quality is the same shader under id 3 + the 4 built-ins; id 3 keeps the square corner.
        const int fills = (int)Builtins(Kind::Fill).size();
        for (bool high : {false, true}) {
            if (!RunEdgeDistance(at, "HL_Whole( vAt )", W, H, box, &shown, high ? 3 + fills : 3)) break;
            bool ok = shown.size() == 5 && shown[0] > 0.44f && shown[1] > 0.35f && shown[2] < 0.02f && (high ? shown[3] < 0.05f : shown[3] > 0.1f) && shown[4] == 0.0f;
            Check(ok, high ? "contour, high quality: full inside, nothing outside, corner rounded" : "contour, normal: full inside, nothing outside, corner kept");
            if (!ok && shown.size() == 5) printf("    %.3f %.3f %.3f %.3f %.3f\n", shown[0], shown[1], shown[2], shown[3], shown[4]);
        }
        // The other fills draw in high quality as well: just inside the edge the cover is full there.
        for (int id : {1, 2}) {
            std::vector<float> n, h;
            if (!RunEdgeDistance(at, "HL_Whole( vAt )", W, H, box, &n, id) || !RunEdgeDistance(at, "HL_Whole( vAt )", W, H, box, &h, id + fills)) break;
            Check(n.size() == 5 && h.size() == 5 && n[1] > 0.3f && h[1] >= n[1], "band and glow: both qualities draw the edge");
        }
    }

    if (argc > 1) {  // the real files
        std::string dir = argv[1], fxh, shader;
        if (ReadFile(dir + "/standardfuncsgfx.fxh", &fxh)) CheckFill(PatchFillShader(fxh, two), 2, "real standardfuncsgfx.fxh");
        else Check(false, "read standardfuncsgfx.fxh");
        if (ReadFile(dir + "/border.shader", &shader)) CheckBorder(PatchLineShader(shader, one), "real border.shader");
        else Check(false, "read border.shader");
    }

    printf("shader_patterns_test: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
