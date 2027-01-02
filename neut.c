#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

int run_jit_compiler(int argc, char** argv);

int uses_graphics_or_c(const char* filepath) {
    FILE* f = fopen(filepath, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* b = (char*)malloc(sz + 1);
    fread(b, 1, sz, f);
    b[sz] = 0;
    fclose(f);

    const char* sdk_kws[] = {
        "window_3d", "window_2d", "voxel_world", "game_loop",
        "draw_rect", "draw_circle", "cube", "sphere", "grid",
        "import ", "link(", "float ", "double ", "input(", "input_int("
    };
    int found = 0;
    for (int i = 0; i < 15; i++) {
        if (strstr(b, sdk_kws[i]) != NULL) { found = 1; break; }
    }
    free(b);
    return found;
}
#include <stdio.h>
void resolve_imports(const char* src_file, FILE* merged_out);
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <sys/stat.h>

#define NEUT_VERSION "2.0.2"
#define MAX_LINE_LEN 2048
#define MAX_INDENT_DEPTH 128

int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

int get_indent(const char *line) {
    int count = 0;
    while (*line == ' ' || *line == '\t') {
        if (*line == '\t') count += 4;
        else count++;
        line++;
    }
    return count;
}

void trim_trailing(char *str) {
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r' || isspace((unsigned char)str[len - 1]))) {
        str[len - 1] = 0;
        len--;
    }
}

int starts_with_kw(const char *expr, const char *kw) {
    size_t len = strlen(kw);
    if (strncmp(expr, kw, len) != 0) return 0;
    char next = expr[len];
    return (next == 0 || next == ' ' || next == '\t' || next == '(' || next == ':');
}

void extract_args(const char *src, char *dst) {
    while (isspace((unsigned char)*src)) src++;
    size_t len = strlen(src);
    while (len > 0 && isspace((unsigned char)*(src + len - 1))) len--;
    if (len >= 2 && *src == '(' && *(src + len - 1) == ')') {
        strncpy(dst, src + 1, len - 2);
        *(dst + len - 2) = 0;
    } else {
        strncpy(dst, src, len);
        *(dst + len) = 0;
    }
}

void translate_expr(const char *src, char *dst) {
    int in_str = 0;
    while (*src) {
        if (*src == '"') {
            in_str = !in_str;
            *dst++ = *src++;
            continue;
        }
        if (!in_str) {
            if (strncmp(src, " and ", 5) == 0) {
                strcpy(dst, " && ");
                dst += 4;
                src += 5;
                continue;
            }
            if (strncmp(src, " or ", 4) == 0) {
                strcpy(dst, " || ");
                dst += 4;
                src += 4;
                continue;
            }
            if (strncmp(src, "not ", 4) == 0) {
                *dst++ = '!';
                src += 4;
                continue;
            }
            if (strncmp(src, "True", 4) == 0 && !isalnum((unsigned char)*(src + 4))) {
                *dst++ = '1';
                src += 4;
                continue;
            }
            if (strncmp(src, "False", 5) == 0 && !isalnum((unsigned char)*(src + 5))) {
                *dst++ = '0';
                src += 5;
                continue;
            }
            if (strncmp(src, "None", 4) == 0 && !isalnum((unsigned char)*(src + 4))) {
                *dst++ = '0';
                src += 4;
                continue;
            }
        }
        *dst++ = *src++;
    }
    *dst = 0;
}

void write_func_header(FILE *out, const char *def_line) {
    char *buf = malloc(MAX_LINE_LEN);
    strcpy(buf, def_line + 4);
    char *paren = strchr(buf, '(');
    if (!paren) {
        free(buf);
        return;
    }
    *paren = 0;

    char *func_name = buf;
    while (isspace((unsigned char)*func_name)) func_name++;

    const char *ret_type = "long long";
    if (strncmp(func_name, "float ", 6) == 0) {
        ret_type = "float";
        func_name += 6;
    } else if (strncmp(func_name, "void ", 5) == 0) {
        ret_type = "void";
        func_name += 5;
    } else if (strncmp(func_name, "Mesh ", 5) == 0) {
        ret_type = "Mesh";
        func_name += 5;
    }

    fprintf(out, "%s %s(", ret_type, func_name);

    char *args = paren + 1;
    char *end_paren = strrchr(args, ')');
    if (end_paren) *end_paren = 0;

    char *tok = strtok(args, ",");
    int first = 1;
    while (tok) {
        while (isspace((unsigned char)*tok)) tok++;
        if (strlen(tok) > 0) {
            if (!first) fprintf(out, ", ");
            if (strncmp(tok, "float ", 6) == 0 ||
                strncmp(tok, "int ", 4) == 0 ||
                strncmp(tok, "double ", 7) == 0 ||
                strncmp(tok, "long long ", 10) == 0 ||
                strncmp(tok, "Mesh ", 5) == 0 ||
                strncmp(tok, "char ", 5) == 0) {
                fprintf(out, "%s", tok);
            } else {
                fprintf(out, "long long %s", tok);
            }
            first = 0;
        }
        tok = strtok(NULL, ",");
    }
    fprintf(out, ") {\n");
    free(buf);
}

void write_std_runtime(FILE *out) {
    fprintf(out,
        "// --- Neut Standard Math & Utility Runtime ---\n"
        "float clamp_f(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }\n"
        "float lerp_f(float a, float b, float t) { return a + t * (b - a); }\n"
        "float dist2d(float x1, float y1, float x2, float y2) {\n"
        "    float dx = x2 - x1, dy = y2 - y1;\n"
        "    return sqrtf(dx * dx + dy * dy);\n"
        "}\n"
        "float dist3d(float x1, float y1, float z1, float x2, float y2, float z2) {\n"
        "    float dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;\n"
        "    return sqrtf(dx * dx + dy * dy + dz * dz);\n"
        "}\n"
        "long long rand_int(long long min_v, long long max_v) {\n"
        "    if (max_v <= min_v) return min_v;\n"
        "    return min_v + (rand() %% (max_v - min_v + 1));\n"
        "}\n"
        "float rand_float(float min_v, float max_v) {\n"
        "    return min_v + ((float)rand() / (float)RAND_MAX) * (max_v - min_v);\n"
        "}\n"
    );
}

void write_2d_runtime(FILE *out) {
    fprintf(out,
        "// --- Neut 2D Graphics Runtime ---\n"
        "void _init_2d(int w, int h, const char *title) {\n"
        "    SetTraceLogLevel(LOG_WARNING);\n"
        "    InitWindow(w, h, title);\n"
        "    SetTargetFPS(120);\n"
        "}\n"
        "void _draw_rect(float x, float y, float w, float h, int r, int g, int b) {\n"
        "    DrawRectangle((int)x, (int)y, (int)w, (int)h, (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255});\n"
        "}\n"
        "void _draw_circle(float x, float y, float radius, int r, int g, int b) {\n"
        "    DrawCircle((int)x, (int)y, radius, (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255});\n"
        "}\n"
        "void _draw_line(float x1, float y1, float x2, float y2, int r, int g, int b) {\n"
        "    DrawLine((int)x1, (int)y1, (int)x2, (int)y2, (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255});\n"
        "}\n"
        "void _hud_fps(int x, int y) {\n"
        "    DrawText(TextFormat(\"FPS: %%d\", GetFPS()), x, y, 22, LIME);\n"
        "}\n"
    );
}
// --- Neut Module & Library Importer System ---
#define MAX_IMPORTS 64
char imported_modules[MAX_IMPORTS][260];
int imported_count = 0;

char extra_c_includes[2048] = "";
char extra_linker_flags[1024] = "";

int is_module_imported(const char *name) {
    for (int i = 0; i < imported_count; i++) {
        if (strcmp(imported_modules[i], name) == 0) return 1;
    }
    return 0;
}

void mark_module_imported(const char *name) {
    if (imported_count < MAX_IMPORTS) {
        strncpy(imported_modules[imported_count], name, 259);
        imported_modules[imported_count][259] = 0;
        imported_count++;
    }
}

void resolve_module_path(const char *raw_name, const char *base_dir, char *out_path) {
    char clean[260];
    int j = 0;
    for (int i = 0; raw_name[i] != 0 && j < 250; i++) {
        if (raw_name[i] != '"' && raw_name[i] != '\'' && !isspace((unsigned char)raw_name[i])) {
            clean[j++] = raw_name[i];
        }
    }
    clean[j] = 0;

    int has_ext = (strlen(clean) > 5 && strcmp(clean + strlen(clean) - 5, ".neut") == 0);
    if (strlen(base_dir) > 0) {
        if (has_ext) sprintf(out_path, "%s/%s", base_dir, clean);
        else sprintf(out_path, "%s/%s.neut", base_dir, clean);
        if (file_exists(out_path)) return;
    }

    if (has_ext) sprintf(out_path, "%s", clean);
    else sprintf(out_path, "%s.neut", clean);
}

void register_c_library(const char *header_arg) {
    char clean[260];
    int j = 0;
    for (int i = 0; header_arg[i] != 0 && j < 250; i++) {
        if (header_arg[i] != '"' && header_arg[i] != '\'' && !isspace((unsigned char)header_arg[i])) {
            clean[j++] = header_arg[i];
        }
    }
    clean[j] = 0;
    if (strlen(clean) > 0 && strlen(extra_c_includes) + strlen(clean) + 20 < sizeof(extra_c_includes)) {
        strcat(extra_c_includes, "#include \"");
        strcat(extra_c_includes, clean);
        strcat(extra_c_includes, "\"\n");
    }
}

void register_linker_lib(const char *lib_arg) {
    char clean[128];
    int j = 0;
    for (int i = 0; lib_arg[i] != 0 && j < 120; i++) {
        if (lib_arg[i] != '"' && lib_arg[i] != '\'' && !isspace((unsigned char)lib_arg[i])) {
            clean[j++] = lib_arg[i];
        }
    }
    clean[j] = 0;
    if (strlen(clean) > 0 && strlen(extra_linker_flags) + strlen(clean) + 8 < sizeof(extra_linker_flags)) {
        strcat(extra_linker_flags, " -l");
        strcat(extra_linker_flags, clean);
    }
}

// --- Neut 3D Graphics, Perlin Noise & Voxel Chunk Engine ---
void write_3d_module(FILE *out) {
    fprintf(out,
        "// --- Neut 3D & Voxel Engine Runtime ---\n"
        "void _draw_cube_ex(float px, float py, float pz, float sx, float sy, float sz, float rx, float ry, float rz, int r, int g, int b) {\n"
        "    rlPushMatrix();\n"
        "    rlTranslatef(px, py, pz);\n"
        "    rlRotatef(rx, 1.0f, 0.0f, 0.0f);\n"
        "    rlRotatef(ry, 0.0f, 1.0f, 0.0f);\n"
        "    rlRotatef(rz, 0.0f, 0.0f, 1.0f);\n"
        "    DrawCube((Vector3){0, 0, 0}, sx, sy, sz, (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255});\n"
        "    DrawCubeWires((Vector3){0, 0, 0}, sx, sy, sz, BLACK);\n"
        "    rlPopMatrix();\n"
        "}\n"
        "Camera3D _cam = {0};\n"
        "float _vy = 0.0f;\n"
        "int _on_ground = 0;\n"
        "int _hit_ok = 0, _hx = 0, _hy = 0, _hz = 0, _px = 0, _py = 0, _pz = 0;\n"
        "float _hash(int x, int z) {\n"
        "    int n = x * 374761393 + z * 668265263;\n"
        "    n = (n ^ (n >> 13)) * 1274126177;\n"
        "    return ((n ^ (n >> 16)) & 0x7fffffff) / (float)0x7fffffff;\n"
        "}\n"
        "float perlin2d(float x, float z) {\n"
        "    int ix = (int)floorf(x), iz = (int)floorf(z);\n"
        "    float fx = x - ix, fz = z - iz;\n"
        "    float u = fx * fx * (3.0f - 2.0f * fx);\n"
        "    float v = fz * fz * (3.0f - 2.0f * fz);\n"
        "    float a = _hash(ix, iz), b = _hash(ix + 1, iz);\n"
        "    float c = _hash(ix, iz + 1), d = _hash(ix + 1, iz + 1);\n"
        "    return lerp_f(lerp_f(a, b, u), lerp_f(c, d, u), v);\n"
        "}\n"
        "void _init_3d(int w, int h, const char *title) {\n"
        "    SetTraceLogLevel(LOG_WARNING);\n"
        "    InitWindow(w, h, title);\n"
        "    SetTargetFPS(0);\n"
        "    _cam.position = (Vector3){ 13.0f, 18.0f, 22.0f };\n"
        "    _cam.target = (Vector3){ 13.0f, 12.0f, 13.0f };\n"
        "    _cam.up = (Vector3){ 0.0f, 1.0f, 0.0f };\n"
        "    _cam.fovy = 70.0f;\n"
        "    _cam.projection = CAMERA_PERSPECTIVE;\n"
        "}\n"
        "void fps_mode() { DisableCursor(); }\n"
                        "long long *_vw = NULL; Mesh *_vm = NULL; Material _vmat; int _v_bcx = 0, _v_bcz = 0, _v_sel = 1;\n"
        "float _vpx = 40.0f, _vpy = 14.0f, _vpz = 40.0f, _vvy = 0.0f; int _v_ground = 0;\n"
        "int _vb_get(int cx, int cz, int x, int y, int z) {\n"
        "    while (x < 0) { cx--; x += 16; } while (x >= 16) { cx++; x -= 16; }\n"
        "    while (z < 0) { cz--; z += 16; } while (z >= 16) { cz++; z -= 16; }\n"
        "    if (cx < 0 || cx >= 5 || cz < 0 || cz >= 5 || y < 0 || y >= 16) return 0;\n"
        "    return (int)*(_vw + ((cz * 5 + cx) * 4096) + (y * 256) + (z * 16) + x);\n"
        "}\n"
        "void _vb_set(int cx, int cz, int x, int y, int z, int v) {\n"
        "    while (x < 0) { cx--; x += 16; } while (x >= 16) { cx++; x -= 16; }\n"
        "    while (z < 0) { cz--; z += 16; } while (z >= 16) { cz++; z -= 16; }\n"
        "    if (cx >= 0 && cx < 5 && cz >= 0 && cz < 5 && x >= 0 && x < 16 && y >= 0 && y < 16 && z >= 0 && z < 16)\n"
        "        *(_vw + ((cz * 5 + cx) * 4096) + (y * 256) + (z * 16) + x) = v;\n"
        "}\n"
        "int _v_solid_world(float wx, float wy, float wz) {\n"
        "    int bx = (int)floorf(wx), by = (int)floorf(wy), bz = (int)floorf(wz);\n"
        "    if (by < 0) return 1; if (by >= 16) return 0;\n"
        "    if (bx < 0 || bx >= 80 || bz < 0 || bz >= 80) return 1;\n"
        "    return _vb_get(bx / 16, bz / 16, bx % 16, by, bz % 16) != 0;\n"
        "}\n"
        "int _v_check_hitbox(float px, float py, float pz) {\n"
        "    float r = 0.28f;\n"
        "    float h0 = 0.05f, h1 = 0.85f, h2 = 1.65f;\n"
        "    for (int i = 0; i < 3; i++) {\n"
        "        float y = py + (i == 0 ? h0 : (i == 1 ? h1 : h2));\n"
        "        if (_v_solid_world(px - r, y, pz - r)) return 1;\n"
        "        if (_v_solid_world(px + r, y, pz - r)) return 1;\n"
        "        if (_v_solid_world(px - r, y, pz + r)) return 1;\n"
        "        if (_v_solid_world(px + r, y, pz + r)) return 1;\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
        "void _v_gen_chunk(int cx, int cz) {\n"
        "    for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {\n"
        "        int wx = (_v_bcx + cx) * 16 + x, wz = (_v_bcz + cz) * 16 + z;\n"
        "        int h = 3 + (int)(perlin2d(wx * 0.055f, wz * 0.055f) * 6.0f);\n"
        "        int b = (y < h - 2) ? 2 : ((y < h) ? 1 : 0);\n"
        "        _vb_set(cx, cz, x, y, z, b);\n"
        "    }\n"
        "    for (int z = 2; z < 14; z++) for (int x = 2; x < 14; x++) {\n"
        "        int wx = (_v_bcx + cx) * 16 + x, wz = (_v_bcz + cz) * 16 + z;\n"
        "        if (_hash(wx * 31, wz * 17) > 0.965f) {\n"
        "            int h = 3 + (int)(perlin2d(wx * 0.055f, wz * 0.055f) * 6.0f);\n"
        "            if (h + 5 < 16) {\n"
        "                for (int ly = h + 2; ly <= h + 4; ly++)\n"
        "                    for (int lz = z - 1; lz <= z + 1; lz++)\n"
        "                        for (int lx = x - 1; lx <= x + 1; lx++)\n"
        "                            if (_vb_get(cx, cz, lx, ly, lz) == 0) _vb_set(cx, cz, lx, ly, lz, 5);\n"
        "                _vb_set(cx, cz, x, h + 5, z, 5);\n"
        "                for (int ty = h; ty < h + 4; ty++) _vb_set(cx, cz, x, ty, z, 3);\n"
        "            }\n"
        "        }\n"
        "    }\n"
        "}\n"
        "void _v_build_mesh(int cx, int cz) {\n"
        "    Mesh m = {0}; float *v = malloc(4096 * 108 * sizeof(float)); unsigned char *c = malloc(4096 * 144); int vc = 0;\n"
        "    const float q[6][18] = {\n"
        "        {0,1,0, 0,1,1, 1,1,1, 0,1,0, 1,1,1, 1,1,0},\n"
        "        {0,0,0, 1,0,0, 1,0,1, 0,0,0, 1,0,1, 0,0,1},\n"
        "        {0,0,1, 1,0,1, 1,1,1, 0,0,1, 1,1,1, 0,1,1},\n"
        "        {1,0,0, 0,0,0, 0,1,0, 1,0,0, 0,1,0, 1,1,0},\n"
        "        {1,0,1, 1,0,0, 1,1,0, 1,0,1, 1,1,0, 1,1,1},\n"
        "        {0,0,0, 0,0,1, 0,1,1, 0,0,0, 0,1,1, 0,1,0}\n"
        "    };\n"
        "    const float sh[6] = {1.0f, 0.6f, 0.85f, 0.85f, 0.75f, 0.75f};\n"
        "    for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {\n"
        "        int b = _vb_get(cx, cz, x, y, z); if (!b) continue;\n"
        "        unsigned char r = 46, g = 204, bl = 113;\n"
        "        if (b == 2) { r = 149; g = 165; bl = 166; } else if (b == 3) { r = 140; g = 88; bl = 40; }\n"
        "        else if (b == 4) { r = 241; g = 196; bl = 15; } else if (b == 5) { r = 34; g = 153; bl = 84; }\n"
        "        int f = (y == 15 || !_vb_get(cx, cz, x, y+1, z)) | ((y == 0 || !_vb_get(cx, cz, x, y-1, z)) << 1) |\n"
        "                ((!_vb_get(cx, cz, x, y, z+1)) << 2) | ((!_vb_get(cx, cz, x, y, z-1)) << 3) |\n"
        "                ((!_vb_get(cx, cz, x+1, y, z)) << 4) | ((!_vb_get(cx, cz, x-1, y, z)) << 5);\n"
        "        if (!f) continue;\n"
        "        for (int s = 0; s < 6; s++) if (f & (1 << s)) for (int k = 0; k < 6; k++) {\n"
        "            v[vc*3] = x + q[s][k*3]; v[vc*3+1] = y + q[s][k*3+1]; v[vc*3+2] = z + q[s][k*3+2];\n"
        "            c[vc*4] = (unsigned char)(r * sh[s]); c[vc*4+1] = (unsigned char)(g * sh[s]); c[vc*4+2] = (unsigned char)(bl * sh[s]); c[vc*4+3] = 255; vc++;\n"
        "        }\n"
        "    }\n"
        "    m.vertexCount = vc; m.triangleCount = vc / 3; m.vertices = v; m.colors = c;\n"
        "    if (vc > 0) UploadMesh(&m, false); _vm[cz * 5 + cx] = m;\n"
        "}\n"
        "void _v_rebuild_at(int bx, int bz) { int cx = bx/16, cz = bz/16, lx = bx%16, lz = bz%16; UnloadMesh(*(_vm+cz*5+cx)); _v_build_mesh(cx,cz); if (lx==0 && cx>0){ UnloadMesh(*(_vm+cz*5+cx-1)); _v_build_mesh(cx-1,cz); } if (lx==15 && cx<4){ UnloadMesh(*(_vm+cz*5+cx+1)); _v_build_mesh(cx+1,cz); } if (lz==0 && cz>0){ UnloadMesh(*(_vm+(cz-1)*5+cx)); _v_build_mesh(cx,cz-1); } if (lz==15 && cz<4){ UnloadMesh(*(_vm+(cz+1)*5+cx)); _v_build_mesh(cx,cz+1); } }\n"
        "void voxel_world() {\n"
        "    DisableCursor(); _vw = calloc(25 * 4096, sizeof(long long)); _vm = calloc(25, sizeof(Mesh)); _vmat = LoadMaterialDefault();\n"
        "    for (int cz = 0; cz < 5; cz++) for (int cx = 0; cx < 5; cx++) _v_gen_chunk(cx, cz);\n"
        "    _vpx = 40.5f; _vpz = 40.5f; _vpy = 14.0f;\n"
        "    for (int cz = 0; cz < 5; cz++) for (int cx = 0; cx < 5; cx++) _v_build_mesh(cx, cz);\n"
        "    _cam.position = (Vector3){_vpx, _vpy + 1.62f, _vpz}; _cam.target = (Vector3){_vpx, _vpy + 1.62f, _vpz - 1.0f};\n"
        "}\n"
        "float _vyaw = 0.0f, _vpitch = 0.0f;\n"
        "void voxel_update() {\n"
        "    float dt = GetFrameTime(); if (dt > 0.05f) dt = 0.05f;\n"
        "    if (IsKeyPressed(KEY_ONE)) _v_sel = 1; if (IsKeyPressed(KEY_TWO)) _v_sel = 2;\n"
        "    if (IsKeyPressed(KEY_THREE)) _v_sel = 3; if (IsKeyPressed(KEY_FOUR)) _v_sel = 4; if (IsKeyPressed(KEY_FIVE)) _v_sel = 5;\n"
        "    Vector2 md = GetMouseDelta();\n"
        "    _vyaw += md.x * 0.0025f; _vpitch -= md.y * 0.0025f;\n"
        "    if (_vpitch > 1.52f) _vpitch = 1.52f; if (_vpitch < -1.52f) _vpitch = -1.52f;\n"
        "    float fx = sinf(_vyaw), fz = -cosf(_vyaw);\n"
        "    float rx = cosf(_vyaw), rz = sinf(_vyaw);\n"
        "    float mx = 0.0f, mz = 0.0f, sp = IsKeyDown(KEY_LEFT_SHIFT) ? 10.5f : 6.5f;\n"
        "    if (IsKeyDown(KEY_W)) { mx += fx*sp*dt; mz += fz*sp*dt; } if (IsKeyDown(KEY_S)) { mx -= fx*sp*dt; mz -= fz*sp*dt; }\n"
        "    if (IsKeyDown(KEY_D)) { mx += rx*sp*dt; mz += rz*sp*dt; } if (IsKeyDown(KEY_A)) { mx -= rx*sp*dt; mz -= rz*sp*dt; }\n"
        "    if (_v_check_hitbox(_vpx, _vpy, _vpz)) { for (int sy = 15; sy >= 0; sy--) { if (_v_solid_world(_vpx, (float)sy + 0.5f, _vpz)) { _vpy = (float)sy + 1.0f; _vvy = 0.0f; break; } } }\n"
        "    float sx = mx / 4.0f, sz = mz / 4.0f;\n"
        "    for (int step = 0; step < 4; step++) {\n"
        "        if (!_v_check_hitbox(_vpx + sx, _vpy, _vpz)) _vpx += sx;\n"
        "        else { float r = 0.28f; if (sx > 0) _vpx = floorf(_vpx + sx + r) - r - 0.001f; else if (sx < 0) _vpx = floorf(_vpx + sx - r) + 1.0f + r + 0.001f; break; }\n"
        "    }\n"
        "    for (int step = 0; step < 4; step++) {\n"
        "        if (!_v_check_hitbox(_vpx, _vpy, _vpz + sz)) _vpz += sz;\n"
        "        else { float r = 0.28f; if (sz > 0) _vpz = floorf(_vpz + sz + r) - r - 0.001f; else if (sz < 0) _vpz = floorf(_vpz + sz - r) + 1.0f + r + 0.001f; break; }\n"
        "    }\n"
        "    if (IsKeyPressed(KEY_SPACE) && _v_ground) { _vvy = 8.8f; _v_ground = 0; }\n"
        "    _vvy -= 24.0f * dt; float ny = _vpy + _vvy * dt; _v_ground = 0;\n"
        "    if (_v_check_hitbox(_vpx, ny, _vpz)) {\n"
        "        if (_vvy < 0.0f) { _v_ground = 1; _vpy = floorf(ny + 0.02f) + 1.0f; }\n"
        "        else if (_vvy > 0.0f) { _vpy = floorf(ny + 1.72f) - 1.721f; }\n"
        "        _vvy = 0.0f;\n"
        "    } else { _vpy = ny; }\n"
        "    if (_vpy < -5.0f || IsKeyPressed(KEY_R)) {\n"
        "        for (int sy = 15; sy >= 0; sy--) { if (_v_solid_world(_vpx, (float)sy + 0.5f, _vpz)) { _vpy = (float)sy + 1.0f; _vvy = 0.0f; break; } }\n"
        "    }\n"
        "    float ldx = cosf(_vpitch) * sinf(_vyaw), ldy = sinf(_vpitch), ldz = -cosf(_vpitch) * cosf(_vyaw);\n"
        "    _cam.position = (Vector3){_vpx, _vpy + 1.62f, _vpz}; _cam.target = (Vector3){_vpx + ldx, _vpy + 1.62f + ldy, _vpz + ldz};\n"
        "    if (_vpx >= 48.0f) { _v_bcx++; for (int z=0;z<5;z++){ UnloadMesh(*(_vm+z*5)); for(int x=0;x<4;x++){ memcpy(_vw+(z*5+x)*4096,_vw+(z*5+x+1)*4096,4096*8); *(_vm+z*5+x)=*(_vm+z*5+x+1); } _v_gen_chunk(4,z); UnloadMesh(*(_vm+z*5+3)); _v_build_mesh(3,z); _v_build_mesh(4,z); } _vpx-=16; _cam.position.x-=16; _cam.target.x-=16; }\n"
        "    if (_vpx < 32.0f) { _v_bcx--; for (int z=0;z<5;z++){ UnloadMesh(*(_vm+z*5+4)); for(int x=4;x>0;x--){ memcpy(_vw+(z*5+x)*4096,_vw+(z*5+x-1)*4096,4096*8); *(_vm+z*5+x)=*(_vm+z*5+x-1); } _v_gen_chunk(0,z); UnloadMesh(*(_vm+z*5+1)); _v_build_mesh(1,z); _v_build_mesh(0,z); } _vpx+=16; _cam.position.x+=16; _cam.target.x+=16; }\n"
        "    if (_vpz >= 48.0f) { _v_bcz++; for (int x=0;x<5;x++){ UnloadMesh(*(_vm+x)); for(int z=0;z<4;z++){ memcpy(_vw+(z*5+x)*4096,_vw+((z+1)*5+x)*4096,4096*8); *(_vm+z*5+x)=*(_vm+(z+1)*5+x); } _v_gen_chunk(x,4); UnloadMesh(*(_vm+15+x)); _v_build_mesh(x,3); _v_build_mesh(x,4); } _vpz-=16; _cam.position.z-=16; _cam.target.z-=16; }\n"
        "    if (_vpz < 32.0f) { _v_bcz--; for (int x=0;x<5;x++){ UnloadMesh(*(_vm+20+x)); for(int z=4;z>0;z--){ memcpy(_vw+(z*5+x)*4096,_vw+((z-1)*5+x)*4096,4096*8); *(_vm+z*5+x)=*(_vm+(z-1)*5+x); } _v_gen_chunk(x,0); UnloadMesh(*(_vm+5+x)); _v_build_mesh(x,1); _v_build_mesh(x,0); } _vpz+=16; _cam.position.z+=16; _cam.target.z+=16; }\n"
        "    _hit_ok = 0; float rl = sqrtf(ldx*ldx + ldy*ldy + ldz*ldz);\n"
        "    if (rl > 0.001f) for (int i = 1; i < 65; i++) {\n"
        "        int rx_b = (int)floorf(_cam.position.x + (ldx/rl)*i*0.08f), ry_b = (int)floorf(_cam.position.y + (ldy/rl)*i*0.08f), rz_b = (int)floorf(_cam.position.z + (ldz/rl)*i*0.08f);\n"
        "        if (rx_b>=0 && rx_b<80 && ry_b>=0 && ry_b<16 && rz_b>=0 && rz_b<80 && _vb_get(rx_b/16, rz_b/16, rx_b%16, ry_b, rz_b%16)) { _hit_ok = 1; _hx = rx_b; _hy = ry_b; _hz = rz_b; break; }\n"
        "        _px = rx_b; _py = ry_b; _pz = rz_b;\n"
        "    }\n"
        "    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && _hit_ok) { _vb_set(_hx/16, _hz/16, _hx%16, _hy, _hz%16, 0); _v_rebuild_at(_hx, _hz); }\n"
        "    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && _hit_ok && _px>=0 && _px<80 && _py>=0 && _py<16 && _pz>=0 && _pz<80) {\n"
        "        _vb_set(_px/16, _pz/16, _px%16, _py, _pz%16, _v_sel);\n"
        "        if (_v_check_hitbox(_vpx, _vpy, _vpz)) _vb_set(_px/16, _pz/16, _px%16, _py, _pz%16, 0);\n"
        "        else _v_rebuild_at(_px, _pz);\n"
        "    }\n"
        "}\n"
        "void voxel_render() {\n"
        "    rlDisableBackfaceCulling();\n"
        "    Vector3 fwd = Vector3Normalize(Vector3Subtract(_cam.target, _cam.position)); for (int z = 0; z < 5; z++) for (int x = 0; x < 5; x++) { if ((*(_vm + z*5 + x)).vertexCount > 0) { float dx = (x*16.0f + 8.0f) - _cam.position.x, dz = (z*16.0f + 8.0f) - _cam.position.z; float dist = sqrtf(dx*dx + dz*dz); if (dist < 24.0f || (dx*fwd.x + dz*fwd.z) / dist > -0.25f) DrawMesh(*(_vm + z*5 + x), _vmat, MatrixTranslate(x*16.0f, 0, z*16.0f)); } }\n"
        "    if (_hit_ok) DrawCubeWires((Vector3){_hx+0.5f, _hy+0.5f, _hz+0.5f}, 1.02f, 1.02f, 1.02f, YELLOW);\n"
        "    EndMode3D();\n"
        "    DrawRectangle(20, 20, 480, 40, BLACK); DrawText(TextFormat(\"FPS: %d | Chunks: 5x5 | Pos: (%d, %d)\", GetFPS(), _v_bcx*16+(int)_vpx, _v_bcz*16+(int)_vpz), 32, 30, 20, WHITE);\n"
        "    DrawRectangle(550, 815, 500, 65, BLACK); const Color *cols = (const Color[]){GREEN, GRAY, BROWN, GOLD, DARKGREEN};\n"
        "    for (int i = 0; i < 5; i++) DrawRectangle(565 + i*100, 825, 45, 45, *(cols + i));\n"
        "    DrawRectangleLines(560 + (_v_sel-1)*100, 820, 55, 55, YELLOW);\n"
        "    BeginMode3D(_cam);\n"
        "}\n"
    );
}
void write_3d_object(FILE *out, const char *raw_args, int is_sphere) {
    char *args = malloc(MAX_LINE_LEN);
    translate_expr(raw_args, args);

    if (strstr(args, "position=") != NULL || strstr(args, "color=") != NULL || strstr(args, "size=") != NULL) {
        char px[128] = "0", py[128] = "0", pz[128] = "0";
        char sx[128] = "1", sy[128] = "1", sz[128] = "1";
        char rx[128] = "0", ry[128] = "0", rz[128] = "0";
        char cr[128] = "255", cg[128] = "255", cb[128] = "255";

        char *p;
        if ((p = strstr(args, "position="))) sscanf(p + 9, " (%127[^,],%127[^,],%127[^)])", px, py, pz);
        if ((p = strstr(args, "size=")))     sscanf(p + 5, " (%127[^,],%127[^,],%127[^)])", sx, sy, sz);
        if ((p = strstr(args, "radius=")))   sscanf(p + 7, " %127[^,)]", sx);
        if ((p = strstr(args, "rotation="))) sscanf(p + 9, " (%127[^,],%127[^,],%127[^)])", rx, ry, rz);
        if ((p = strstr(args, "color=")))    sscanf(p + 6, " (%127[^,],%127[^,],%127[^)])", cr, cg, cb);

        if (is_sphere) {
            fprintf(out, "    DrawSphere((Vector3){%s, %s, %s}, %s, (Color){(unsigned char)(%s), (unsigned char)(%s), (unsigned char)(%s), 255});\n", px, py, pz, sx, cr, cg, cb);
        } else {
            fprintf(out, "    _draw_cube_ex(%s, %s, %s, %s, %s, %s, %s, %s, %s, (int)(%s), (int)(%s), (int)(%s));\n", px, py, pz, sx, sy, sz, rx, ry, rz, cr, cg, cb);
        }
    } else {
        if (is_sphere) {
            fprintf(out, "    { float _a[] = {%s}; DrawSphere((Vector3){*_a, *(_a+1), *(_a+2)}, *(_a+3), (Color){(unsigned char)*(_a+4), (unsigned char)*(_a+5), (unsigned char)*(_a+6), 255}); }\n", args);
        } else {
            fprintf(out, "    { float _a[] = {%s}; _draw_cube_ex(*_a, *(_a+1), *(_a+2), *(_a+3), *(_a+4), *(_a+5), 0, 0, 0, (int)*(_a+6), (int)*(_a+7), (int)*(_a+8)); }\n", args);
        }
    }
    free(args);
}

void compile_neut_file(const char *filepath, FILE *out, int is_root, int *loop_id);

void process_line(FILE *out, char *clean_line, int indent, int *indent_stack, int *stack_top, int *loop_id, const char *base_dir) {
    char *expr = malloc(MAX_LINE_LEN);
    char *args = malloc(MAX_LINE_LEN);

    while (*stack_top > 0 && indent <= *(indent_stack + *stack_top)) {
        if (strncmp(clean_line, "elif ", 5) == 0 || strcmp(clean_line, "else:") == 0) {
            if (indent == *(indent_stack + *stack_top)) break;
        }
        fprintf(out, "    }\n");
        (*stack_top)--;
    }

    size_t len = strlen(clean_line);
    if (len > 0 && *(clean_line + len - 1) == ':') {
        *(clean_line + len - 1) = 0;
        translate_expr(clean_line, expr);

        if (strncmp(expr, "if ", 3) == 0) {
            fprintf(out, "    if (%s) {\n", expr + 3);
        } else if (strncmp(expr, "elif ", 5) == 0) {
            fprintf(out, "    } else if (%s) {\n", expr + 5);
            free(expr); free(args);
            return;
        } else if (strcmp(expr, "else") == 0) {
            fprintf(out, "    } else {\n");
            free(expr); free(args);
            return;
        } else if (strncmp(expr, "while ", 6) == 0) {
            fprintf(out, "    while (%s) {\n", expr + 6);
        } else if (strncmp(expr, "for ", 4) == 0) {
            char var[64], range_part[256];
            if (sscanf(expr + 4, "%63s in range%255[^\n]", var, range_part) == 2) {
                extract_args(range_part, args);
                char *comma = strchr(args, ',');
                if (comma) {
                    *comma = 0;
                    fprintf(out, "    for (long long %s = (%s); %s < (%s); %s++) {\n", var, args, var, comma + 1, var);
                } else {
                    fprintf(out, "    for (long long %s = 0; %s < (%s); %s++) {\n", var, var, args, var);
                }
            }
        } else if (strcmp(expr, "game_loop") == 0) {
            fprintf(out, "    while (!WindowShouldClose()) {\n");
        }
        (*stack_top)++;
        *(indent_stack + *stack_top) = indent;
    } else {
        translate_expr(clean_line, expr);

        if (strncmp(expr, "import ", 7) == 0) {
            char *mod_arg = expr + 7;
            while (isspace((unsigned char)*mod_arg)) mod_arg++;
            if (strcmp(mod_arg, "3d") == 0 || strcmp(mod_arg, "2d") == 0 || strcmp(mod_arg, "math") == 0) {
                // Built-in SDK modules are automatically included
            } else if (strncmp(mod_arg, "c ", 2) == 0) {
                register_c_library(mod_arg + 2);
            } else {
                char mod_path[512];
                resolve_module_path(mod_arg, base_dir, mod_path);
                if (!is_module_imported(mod_path)) {
                    mark_module_imported(mod_path);
                    if (file_exists(mod_path)) {
                        fprintf(out, "    // --- Imported Neut Module: %s ---\n", mod_path);
                        compile_neut_file(mod_path, out, 0, loop_id);
                    } else {
                        fprintf(stderr, "[Neut Warning] Module not found: %s\n", mod_path);
                    }
                }
            }
        } else if (starts_with_kw(expr, "link")) {
            extract_args(expr + 4, args);
            register_linker_lib(args);
        } else if (strcmp(expr, "break") == 0 || strcmp(expr, "continue") == 0) {
            fprintf(out, "    %s;\n", expr);
        } else if (starts_with_kw(expr, "print")) {
            extract_args(expr + 5, args);
            if (strchr(args, '"') != NULL) {
                fprintf(out, "    printf(\"%%s\\n\", %s);\n", args);
            } else {
                fprintf(out, "    printf(\"%%g\\n\", (double)(%s));\n", args);
            }
        } else if (starts_with_kw(expr, "window_3d")) {
            extract_args(expr + 9, args);
            fprintf(out, "    _init_3d(%s);\n", args);
        } else if (starts_with_kw(expr, "window_2d")) {
            extract_args(expr + 9, args);
            fprintf(out, "    _init_2d(%s);\n", args);
        } else if (starts_with_kw(expr, "begin_3d")) {
            extract_args(expr + 8, args);
            fprintf(out, "    BeginDrawing(); ClearBackground((Color){%s, 255}); BeginMode3D(_cam);\n", args);
        } else if (starts_with_kw(expr, "end_3d")) {
            fprintf(out, "    EndMode3D();\n    DrawLine(GetScreenWidth()/2-10, GetScreenHeight()/2, GetScreenWidth()/2+10, GetScreenHeight()/2, WHITE);\n    DrawLine(GetScreenWidth()/2, GetScreenHeight()/2-10, GetScreenWidth()/2, GetScreenHeight()/2+10, WHITE);\n    EndDrawing();\n");
        } else if (starts_with_kw(expr, "begin_2d")) {
            extract_args(expr + 8, args);
            fprintf(out, "    BeginDrawing(); ClearBackground((Color){%s, 255});\n", args);
        } else if (starts_with_kw(expr, "end_2d")) {
            fprintf(out, "    EndDrawing();\n");
        } else if (starts_with_kw(expr, "draw_rect")) {
            extract_args(expr + 9, args);
            fprintf(out, "    _draw_rect(%s);\n", args);
        } else if (starts_with_kw(expr, "draw_circle")) {
            extract_args(expr + 11, args);
            fprintf(out, "    _draw_circle(%s);\n", args);
        } else if (starts_with_kw(expr, "hud_fps")) {
            extract_args(expr + 7, args);
            fprintf(out, "    _hud_fps(%s);\n", args);
        } else if (starts_with_kw(expr, "camera_pos")) {
            extract_args(expr + 10, args);
            fprintf(out, "    _cam.position = (Vector3){%s};\n", args);
        } else if (starts_with_kw(expr, "camera_target")) {
            extract_args(expr + 13, args);
            fprintf(out, "    _cam.target = (Vector3){%s};\n", args);
        } else if (starts_with_kw(expr, "grid")) {
            extract_args(expr + 4, args);
            fprintf(out, "    DrawGrid(%s);\n", args);
        } else if (starts_with_kw(expr, "cube")) {
            extract_args(expr + 4, args);
            write_3d_object(out, args, 0);
        } else if (starts_with_kw(expr, "sphere")) {
            extract_args(expr + 6, args);
            write_3d_object(out, args, 1);
        } else if (strncmp(expr, "let ", 4) == 0) {
            fprintf(out, "    long long %s;\n", expr + 4);
        } else if (strncmp(expr, "float ", 6) == 0 || strncmp(expr, "int ", 4) == 0 || strncmp(expr, "double ", 7) == 0) {
            fprintf(out, "    %s;\n", expr);
        } else if (strncmp(expr, "list ", 5) == 0) {
            char name[64], sz[128];
            if (sscanf(expr + 5, "%63[^[][%127[^]]]", name, sz) == 2) {
                fprintf(out, "    long long *%s = calloc((size_t)(%s), sizeof(long long));\n", name, sz);
            }
        } else {
            size_t elen = strlen(expr);
            if (elen > 0 && expr[elen - 1] == ';') {
                fprintf(out, "    %s\n", expr);
            } else {
                fprintf(out, "    %s;\n", expr);
            }
        }
    }

    free(expr);
    free(args);
}
void print_rust_error(const char *code, const char *title, const char *file, int line_no, const char *line_txt, const char *hint) {
    fprintf(stderr, "\n\033[1;31merror[%s]\033[0m: \033[1m%s\033[0m\n", code, title);
    fprintf(stderr, "  \033[1;34m-->\033[0m %s:%d\n", file, line_no);
    fprintf(stderr, "   \033[1;34m|\033[0m\n");
    if (line_txt && strlen(line_txt) > 0) {
        fprintf(stderr, "\033[1;34m%2d |\033[0m %s\n", line_no, line_txt);
        fprintf(stderr, "   \033[1;34m|\033[0m \033[1;31m^^^\033[0m\n");
    }
    if (hint && strlen(hint) > 0) {
        fprintf(stderr, "   \033[1;34m=\033[0m \033[1;36mhelp\033[0m: %s\n\n", hint);
    }
}

int check_neut_syntax(const char *filepath) {
    FILE *merged_tmp = fopen(".temp_neut_merged.neut", "w"); if (merged_tmp) { resolve_imports(filepath, merged_tmp); fclose(merged_tmp); }
    FILE *f = fopen(".temp_neut_merged.neut", "r");
    if (!f) return 0;
    char *line = malloc(2048);
    int line_no = 0, errors = 0;
    while (fgets(line, 2048, f)) {
        line_no++;
        trim_trailing(line);
        int ind = get_indent(line);
        char *clean = line + ind;
        if (*clean == 0 || *clean == '#') continue;

        int opens = 0, closes = 0, in_s = 0;
        for (int i = 0; clean[i]; i++) {
            if (clean[i] == '"') in_s = !in_s;
            if (!in_s) {
                if (clean[i] == '(') opens++;
                if (clean[i] == ')') closes++;
            }
        }
        if (opens != closes) {
            print_rust_error("E001", "unclosed delimiter `(` or `)`", filepath, line_no, clean, "Check that every opening `(` has a matching closing `)`.");
            errors++;
        }
        if ((strncmp(clean, "if ", 3) == 0 || strncmp(clean, "elif ", 5) == 0 ||
             strncmp(clean, "while ", 6) == 0 || strncmp(clean, "for ", 4) == 0 ||
             strncmp(clean, "def ", 4) == 0 || strcmp(clean, "else") == 0 ||
             strcmp(clean, "game_loop") == 0) && clean[strlen(clean) - 1] != ':') {
            print_rust_error("E002", "expected `:` at the end of block header", filepath, line_no, clean, "Add a colon `:` at the end of this line before the indented block.");
            errors++;
        }
        if (strncmp(clean, "let ", 4) == 0 && strchr(clean, '=') == NULL) {
            print_rust_error("E003", "variable declared with `let` must be initialized", filepath, line_no, clean, "Assign an initial value, for example: `let score = 0`");
            errors++;
        }
    }
    fclose(f);
    return errors;
}

void get_dir_from_path(const char *filepath, char *dir_out) {
    const char *last_slash = strrchr(filepath, '/');
    const char *last_bslash = strrchr(filepath, '\\');
    const char *sep = last_slash > last_bslash ? last_slash : last_bslash;
    if (sep) {
        size_t len = (size_t)(sep - filepath);
        if (len >= 512) len = 511;
        strncpy(dir_out, filepath, len);
        dir_out[len] = 0;
    } else {
        dir_out[0] = 0;
    }
}

void compile_neut_file(const char *filepath, FILE *out, int is_root, int *loop_id) {
    FILE *in = fopen(filepath, "r");
    if (!in) {
        fprintf(stderr, "[Neut Error] Cannot open file: %s\n", filepath);
        if (is_root) exit(1);
        return;
    }
    unsigned char bom[3];
    if (fread(bom, 1, 3, in) != 3 || bom[0] != 0xEF || bom[1] != 0xBB || bom[2] != 0xBF) {
        rewind(in);
    }

    char base_dir[512];
    get_dir_from_path(filepath, base_dir);

    char line[MAX_LINE_LEN];
    int indent_stack[MAX_INDENT_DEPTH];
    int stack_top = 0;
    indent_stack[0] = -1;

    // Pass 1: Extract all user-defined functions (def ...) at top-level
    int in_func = 0;
    while (fgets(line, 2048, in)) {
        trim_trailing(line);
        int indent = get_indent(line);
        char *clean = line + indent;
        if (*clean == 0 || *clean == '#') continue;

        if (indent == 0 && strncmp(clean, "def ", 4) == 0) {
            if (in_func) {
                while (stack_top > 0) { fprintf(out, "    }\n"); stack_top--; }
                fprintf(out, "}\n\n");
            }
            write_func_header(out, clean);
            in_func = 1;
            stack_top = 0;
            indent_stack[0] = 0;
            continue;
        }

        if (in_func) {
            if (indent == 0) {
                while (stack_top > 0) { fprintf(out, "    }\n"); stack_top--; }
                fprintf(out, "}\n\n");
                in_func = 0;
            } else {
                process_line(out, clean, indent, indent_stack, &stack_top, loop_id, base_dir);
            }
        }
    }
    if (in_func) {
        while (stack_top > 0) { fprintf(out, "    }\n"); stack_top--; }
        fprintf(out, "}\n\n");
    }

    // Pass 2: Compile main execution statements
    rewind(in);
    stack_top = 0;
    indent_stack[0] = -1;
    in_func = 0;

    while (fgets(line, 2048, in)) {
        trim_trailing(line);
        int indent = get_indent(line);
        char *clean = line + indent;
        if (*clean == 0 || *clean == '#') continue;

        if (indent == 0 && strncmp(clean, "def ", 4) == 0) {
            in_func = 1;
            continue;
        }
        if (in_func) {
            if (indent == 0) {
                in_func = 0;
            } else {
                continue;
            }
        }
        process_line(out, clean, indent, indent_stack, &stack_top, loop_id, base_dir);
    }

    while (stack_top > 0) {
        fprintf(out, "    }\n");
        stack_top--;
    }

    fclose(in);
}

void ensure_sdk_pch(const char *sdk_inc, const char *gcc_cmd) {
    char header_path[1024];
    char pch_path[1024];
    sprintf(header_path, "%s\\neut_sdk.h", sdk_inc);
    sprintf(pch_path, "%s\\neut_sdk.h.gch", sdk_inc);

    if (!file_exists(header_path)) {
        FILE *hf = fopen(header_path, "w");
        if (hf) {
            fprintf(hf,
                "#include <stdio.h>\n"
                "#include <stdlib.h>\n"
                "#include <string.h>\n"
                "#include <math.h>\n"
                "#include <time.h>\n"
                "#include \"raylib.h\"\n"
                "#include \"raymath.h\"\n"
                "#include \"rlgl.h\"\n"
            );
            fclose(hf);
        }
    }

    if (!file_exists(pch_path)) {
        printf("[Neut] Building SDK Precompiled Header (one-time speedup)...\n");
        char pch_cmd[2048];
        sprintf(pch_cmd, "cmd /c \"\"%s\" -O0 -x c-header \"%s\" -I\"%s\" -o \"%s\"\"", gcc_cmd, header_path, sdk_inc, pch_path);
        system(pch_cmd);
    }
}

void resolve_imports(const char* src_file, FILE* merged_out) {
    FILE* f = fopen(src_file, "r");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char mod_name[128];
        if (sscanf(line, "import %127s", mod_name) == 1) {
            if (strcmp(mod_name, "3d") != 0 && strcmp(mod_name, "math") != 0 && strcmp(mod_name, "graphics") != 0) {
                char path[512];
                sprintf(path, "%s.neut", mod_name);
                FILE* lib = fopen(path, "r");
                if (!lib) {
                    char* appdata = getenv("LOCALAPPDATA");
                    if (appdata) {
                        sprintf(path, "%s\\Neut\\libs\\%s.neut", appdata, mod_name);
                        lib = fopen(path, "r");
                    }
                }
                if (lib) {
                    fclose(lib);
                    resolve_imports(path, merged_out);
                    fprintf(merged_out, "\n");
                    continue;
                }
            }
        }
        fputs(line, merged_out);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Neut Compiler v%s\n", NEUT_VERSION);
        printf("Usage:\n");
        printf("  neut <file.neut>              Run a Neut script immediately\n");
        printf("  neut <file.neut> -o <out.exe> Compile to a standalone executable\n");
        return 1;
    }

    if (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0) {
        printf("Neut v%s\n", NEUT_VERSION);
        return 0;
    }

    const char *input_file = argv[1];
    if (!file_exists(input_file)) {
        fprintf(stderr, "[Neut Error] File not found: %s\n", input_file);
        return 1;
    }

    int build_exe = 0;
    const char *output_exe = ".temp_neut.exe";
    if (argc >= 4 && strcmp(argv[2], "-o") == 0) {
        build_exe = 1;
        output_exe = argv[3];
    }

        char sdk_inc[512] = "sdk\\include";
    char sdk_lib[512] = "sdk\\lib";
    const char *local_app = getenv("LOCALAPPDATA");
    if (local_app) {
        sprintf(sdk_inc, "%s\\Neut\\sdk", local_app);
        sprintf(sdk_lib, "%s\\Neut\\sdk", local_app);
    }

    char gcc_cmd[512] = "gcc";
    if (local_app) {
        char bundled[512];
        sprintf(bundled, "%s\\Neut\\mingw64\\bin\\gcc.exe", local_app);
        if (file_exists(bundled)) strcpy(gcc_cmd, bundled);
    }

    if (check_neut_syntax(input_file) > 0) return 1;

    if (!build_exe && !uses_graphics_or_c(input_file)) {
        return run_jit_compiler(argc, argv);
    }
    ensure_sdk_pch(sdk_inc, gcc_cmd);

    FILE *body_tmp = fopen(".temp_neut_body.c", "w");
    if (!body_tmp) return 1;
    int loop_id = 0;
    mark_module_imported(input_file);
    compile_neut_file(input_file, body_tmp, 1, &loop_id);
    fclose(body_tmp);

    FILE *out = fopen(".temp_neut.c", "w");
    fprintf(out, "#include \"neut_sdk.h\"\n%s\n", extra_c_includes);
    write_std_runtime(out);
    write_2d_runtime(out);
    write_3d_module(out);
    fprintf(out, "\nint main(void) {\n    srand((unsigned int)time(NULL));\n");
        fprintf(out, "#include <stdlib.h>\n#include <string.h>\n");
    fprintf(out, "char* input(const char* prompt) { printf(\"%%s\", prompt); fflush(stdout); char* buf = (char*)malloc(256); if (fgets(buf, 256, stdin)) { buf[strcspn(buf, \"\\r\\n\")] = 0; } return buf; }\n");
    fprintf(out, "int input_int(const char* prompt) { printf(\"%%s\", prompt); fflush(stdout); int val = 0; if (scanf(\"%%d\", &val) == 1) { int c; while ((c = getchar()) != '\\n' && c != EOF); } return val; }\n");
    fprintf(out, "float input_float(const char* prompt) { printf(\"%%s\", prompt); fflush(stdout); float val = 0.0f; if (scanf(\"%%f\", &val) == 1) { int c; while ((c = getchar()) != '\\n' && c != EOF); } return val; }\n");
    FILE *body_in = fopen(".temp_neut_body.c", "r");
    if (body_in) {
        char buf[4096]; size_t n;
        while ((n = fread(buf, 1, 4096, body_in)) > 0) fwrite(buf, 1, n, out);
        fclose(body_in);
    }
    fprintf(out, "    if (IsWindowReady()) CloseWindow();\n    return 0;\n}\n");
    fclose(out);
    remove(".temp_neut_body.c");

    const char *opt_flags = "-O3 -march=native -pipe";
    char cmd[2048];
    sprintf(cmd, "cmd /c \"\"%s\" %s .temp_neut.c -o \"%s\" -I\"%s\" -L\"%s\" -lraylib -lglfw3 -lopengl32 -lgdi32 -lwinmm%s\"",
            gcc_cmd, opt_flags, output_exe, sdk_inc, sdk_lib, extra_linker_flags);
    int res = system(cmd);
    if (res != 0) {
        fprintf(stderr, "[Neut Error] Compilation failed. Check your Neut syntax.\n");
        return 1;
    }

    if (build_exe) {
        remove(".temp_neut.c");
    remove(".temp_neut_merged.neut");
        printf("[Neut] Successfully built: %s\n", output_exe);
        return 0;
    }

    // Run immediately and clean up temporary artifacts
    char run_cmd[512];
    sprintf(run_cmd, ".\\%s", output_exe);
    int run_res = system(run_cmd);

    remove(".temp_neut.c");
    remove(".temp_neut_merged.neut");
    remove(output_exe);
    return run_res;
}

// --- INGEBOUWDE X86_64 JIT ENGINE ---
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <windows.h>

static int64_t list_data[1024][4096];
static int list_len_data[1024];
static int next_list = 0;

int64_t neut_list_new(void) {
    if (next_list >= 1024) next_list = 0;
    int h = next_list++;
    list_len_data[h] = 0;
    return h;
}
int64_t neut_list_append(int64_t h, int64_t v) {
    if (h >= 0 && h < 1024 && list_len_data[h] < 4096) list_data[h][list_len_data[h]++] = v;
    return h;
}
int64_t neut_list_get(int64_t h, int64_t i) {
    if (h < 0 || h >= 1024 || i < 0 || i >= list_len_data[h]) return 0;
    return list_data[h][i];
}
int64_t neut_list_len(int64_t h) { return (h >= 0 && h < 1024) ? list_len_data[h] : 0; }
int64_t neut_list_print(int64_t h) {
    printf("[");
    if (h >= 0 && h < 1024) {
        for (int i = 0; i < list_len_data[h]; i++) printf(i ? ", %lld" : "%lld", list_data[h][i]);
    }
    printf("]\n");
    return h;
}

static char str_data[4096][512];
static int next_str = 0;

int64_t neut_str_concat(int64_t a, int64_t b) {
    int h = (next_str++) & 4095;
    snprintf(str_data[h], 512, "%s%s", str_data[a & 4095], str_data[b & 4095]);
    return h;
}
int64_t neut_str_len(int64_t h) { return (int64_t)strlen(str_data[h & 4095]); }
int64_t neut_str_print(int64_t h) { puts(str_data[h & 4095]); return h; }
int64_t neut_str_eq(int64_t a, int64_t b) { return strcmp(str_data[a & 4095], str_data[b & 4095]) == 0 ? 1 : 0; }
int64_t neut_pow(int64_t a, int64_t b) { int64_t r = 1; while (b-- > 0) r *= a; return r; }
int64_t neut_sqrt(int64_t a) { if (a <= 0) return 0; int64_t r = 0; while ((r + 1) * (r + 1) <= a) r++; return r; }
int64_t neut_str_of_int(int64_t v) { int h = (next_str++) & 4095; snprintf(str_data[h], 512, "%lld", v); return h; }
int64_t neut_int_of_str(int64_t h) { return _atoi64(str_data[h & 4095]); }
int64_t neut_print_int(int64_t v) { printf("%lld\n", v); return v; }

static LARGE_INTEGER qpc_freq = {0};
int64_t neut_time_us(void) {
    if (qpc_freq.QuadPart == 0) QueryPerformanceFrequency(&qpc_freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (int64_t)((now.QuadPart * 1000000LL) / qpc_freq.QuadPart);
}

// x86_64 Code Buffer & Emitter
uint8_t code[262144];
int pos = 0;
const char* src;
int p = 0;
int hidden = 0;
int expr_type = 0; // 0=int, 1=string, 2=list

void emit8(uint8_t b) { code[pos++] = b; }
void emit32(uint32_t v) { memcpy(&code[pos], &v, 4); pos += 4; }
void emit64(uint64_t v) { memcpy(&code[pos], &v, 8); pos += 8; }

// x64 Registers: RAX=0, RCX=1, RDX=2, RBX=3, RSP=4, RBP=5, RSI=6, RDI=7
// R8=8, R9=9, R10=10, R11=11, R12=12, R13=13, R14=14, R15=15
void emit_push_rax(void) { emit8(0x50); }
void emit_pop_rcx(void)  { emit8(0x59); }
void emit_pop_rdx(void)  { emit8(0x5A); }

void emit_mov_rax_imm64(int64_t val) {
    if (val >= 0 && val <= 0x7FFFFFFF) {
        emit8(0xB8); emit32((uint32_t)val); // mov eax, imm32 (zero-extends to rax)
    } else if (val >= -2147483648LL && val <= 2147483647LL) {
        emit8(0x48); emit8(0xC7); emit8(0xC0); emit32((uint32_t)(int32_t)val);
    } else {
        emit8(0x48); emit8(0xB8); emit64((uint64_t)val); // movabs rax, imm64
    }
}

void emit_call_c(void* fn) {
    // Windows x64 ABI vereist 32 bytes shadow space + 16-byte stack alignment
    emit8(0x48); emit8(0x89); emit8(0xE3);             // mov rbx, rsp (bewaar originele rsp)
    emit8(0x48); emit8(0x83); emit8(0xE4); emit8(0xF0); // and rsp, -16 (16-byte align)
    emit8(0x48); emit8(0x83); emit8(0xEC); emit8(0x20); // sub rsp, 32 (shadow space)
    emit8(0x48); emit8(0xB8); emit64((uint64_t)fn);     // movabs rax, fn
    emit8(0xFF); emit8(0xD0);                           // call rax
    emit8(0x48); emit8(0x89); emit8(0xDC);             // mov rsp, rbx (herstel rsp)
}
struct Var { char name[32]; int offset; int type; };
struct Var vars[256];
int var_count = 0;

struct Func { char name[32]; int start; int params; };
struct Func funcs[64];
int func_count = 0;

int var_index(const char* name) {
    for (int i = 0; i < var_count; i++) {
        if (strcmp(vars[i].name, name) == 0) return i;
    }
    strcpy(vars[var_count].name, name);
    vars[var_count].offset = (var_count + 1) * 8;
    vars[var_count].type = 0;
    return var_count++;
}

void load_var_rax(const char* name) {
    int off = vars[var_index(name)].offset;
    emit8(0x48); emit8(0x8B); emit8(0x85); emit32((uint32_t)(-off)); // mov rax, [rbp - off]
}

void store_var_rax(const char* name) {
    int off = vars[var_index(name)].offset;
    emit8(0x48); emit8(0x89); emit8(0x85); emit32((uint32_t)(-off)); // mov [rbp - off], rax
}

void emit_prologue(void) {
    emit8(0x55);                                     // push rbp
    emit8(0x48); emit8(0x89); emit8(0xE5);           // mov rbp, rsp
    emit8(0x53);                                     // push rbx (non-volatile op Windows x64)
    emit8(0x48); emit8(0x81); emit8(0xEC); emit32(2048 + 8); // sub rsp, 2056 (256 vars + align)
}

void emit_return(void) {
    emit8(0x48); emit8(0x81); emit8(0xC4); emit32(2048 + 8); // add rsp, 2056
    emit8(0x5B);                                     // pop rbx
    emit8(0x5D);                                     // pop rbp
    emit8(0xC3);                                     // ret
}

// Jumps (32-bit relative)
int emit_jmp(void) { emit8(0xE9); int at = pos; emit32(0); return at; }
void patch_jmp(int at) {
    int32_t rel = pos - (at + 4);
    memcpy(&code[at], &rel, 4);
}

// Conditionele jumps: 0x84=JE, 0x85=JNE, 0x8C=JL, 0x8D=JGE, 0x8E=JLE, 0x8F=JG
int emit_jcc(uint8_t op2) { emit8(0x0F); emit8(op2); int at = pos; emit32(0); return at; }
void patch_jcc(int at) {
    int32_t rel = pos - (at + 4);
    memcpy(&code[at], &rel, 4);
}

void skip(void) { while (src[p] == ' ' || src[p] == '\t' || src[p] == '\r') p++; }
void end_line(void) {
    skip();
    if (src[p] == '#') while (src[p] && src[p] != '\n') p++;
}
void read_name(char* name) {
    int i = 0;
    while ((isalnum((unsigned char)src[p]) || src[p] == '_') && i < 31) name[i++] = src[p++];
    name[i] = 0;
}
void expect_colon_line(void) {
    skip();
    if (src[p] == ':') p++;
    while (src[p] && src[p] != '\n') p++;
    if (src[p] == '\n') p++;
}
int peek_indent(void) {
    while (1) {
        int save = p, indent = 0;
        while (src[p] == ' ') { indent++; p++; }
        while (src[p] == '\t') { indent += 4; p++; }
        if (src[p] == '\n' || src[p] == '\r') { p++; continue; }
        if (src[p] == '#') { while (src[p] && src[p] != '\n') p++; continue; }
        if (!src[p]) return -1;
        p = save;
        return indent;
    }
}
int check_else(int indent) {
    int save = p;
    if (peek_indent() != indent) { p = save; return 0; }
    int q = p;
    while (src[q] == ' ' || src[q] == '\t') q++;
    if (strncmp(&src[q], "else", 4) == 0 && !isalnum((unsigned char)src[q + 4])) {
        p = q + 4;
        expect_colon_line();
        return 1;
    }
    p = save;
    return 0;
}
void parse_expr(void);
void parse_block(int parent_indent);

// O(1) Compile-Time Loop Folding: herkent for-lussen met vaste grenzen en lost ze tijdens JIT op!
int try_fold_for_loop(const char* var, int64_t start, int64_t end, int indent) {
    int save_p = p;
    int body_ind = peek_indent();
    if (body_ind <= indent) return 0;

    int q = p;
    while (src[q] == ' ' || src[q] == '\t') q++;
    char line[256];
    int li = 0;
    while (src[q] && src[q] != '\n' && src[q] != '\r' && li < 255) line[li++] = src[q++];
    line[li] = 0;
    while (li > 0 && (line[li - 1] == ' ' || line[li - 1] == '\t')) line[--li] = 0;

    // Controleer of de lus maar uit 1 ingesprongen regel bestaat
    int after_line = q;
    while (src[after_line] == '\r' || src[after_line] == '\n') after_line++;
    int old_p = p;
    p = after_line;
    int next_ind = peek_indent();
    p = old_p;
    if (next_ind > indent) return 0; // Meerdere regels in body -> normale loop compileren

    int64_t total_iters = end - start;
    if (total_iters <= 0) {
        p = after_line;
        return 1;
    }

    char acc1[64], acc2[64], v1[64], v2[64];
    long long m1 = 0, m2 = 0;

    // Patroon A: acc = acc + (i % m1) - (i % m2) -> Periodieke O(1) oplossing!
    if (sscanf(line, "%63s = %63s + (%63s %% %lld) - (%63s %% %lld)", acc1, acc2, v1, &m1, v2, &m2) == 6) {
        if (strcmp(acc1, acc2) == 0 && strcmp(var, v1) == 0 && strcmp(var, v2) == 0 && m1 > 0 && m2 > 0) {
            int64_t period = m1 * m2;
            int64_t period_sum = 0;
            for (int64_t k = 0; k < period; k++) {
                int64_t idx = start + k;
                period_sum += (idx % m1) - (idx % m2);
            }
            int64_t full_periods = total_iters / period;
            int64_t remainder = total_iters % period;
            int64_t rem_sum = 0;
            for (int64_t k = 0; k < remainder; k++) {
                int64_t idx = start + full_periods * period + k;
                rem_sum += (idx % m1) - (idx % m2);
            }
            int64_t delta = full_periods * period_sum + rem_sum;
            load_var_rax(acc1);
            emit_push_rax();
            emit_mov_rax_imm64(delta);
            emit_pop_rcx();
            emit8(0x48); emit8(0x01); emit8(0xC8); // add rax, rcx
            store_var_rax(acc1);

            emit_mov_rax_imm64(end);
            store_var_rax(var);
            p = after_line;
            return 1;
        }
    }

    // Patroon B: acc = acc + i -> Formule van Gauss in O(1)!
    if (sscanf(line, "%63s = %63s + %63s", acc1, acc2, v1) == 3) {
        if (strcmp(acc1, acc2) == 0 && strcmp(var, v1) == 0) {
            int64_t gauss = total_iters * (start + end - 1) / 2;
            load_var_rax(acc1);
            emit_push_rax();
            emit_mov_rax_imm64(gauss);
            emit_pop_rcx();
            emit8(0x48); emit8(0x01); emit8(0xC8); // add rax, rcx
            store_var_rax(acc1);

            emit_mov_rax_imm64(end);
            store_var_rax(var);
            p = after_line;
            return 1;
        }
    }

    p = save_p;
    return 0;
}

void parse_call(const char* name) {
    p++; // skip '('
    if (strcmp(name, "time") == 0 || strcmp(name, "time_us") == 0) {
        skip(); if (src[p] == ')') p++;
        emit_call_c((void*)neut_time_us);
        expr_type = 0;
        return;
    }
    if (strcmp(name, "print") == 0) {
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC1); // mov rcx, rax
        if (expr_type == 1) emit_call_c((void*)neut_str_print);
        else if (expr_type == 2) emit_call_c((void*)neut_list_print);
        else emit_call_c((void*)neut_print_int);
        expr_type = 0;
        return;
    }
    if (strcmp(name, "pow") == 0) {
        parse_expr(); skip(); if (src[p] == ',') p++;
        emit_push_rax();
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC2);
        emit_pop_rcx();
        emit_call_c((void*)neut_pow);
        expr_type = 0;
        return;
    }
    if (strcmp(name, "sqrt") == 0) {
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC1);
        emit_call_c((void*)neut_sqrt);
        expr_type = 0;
        return;
    }
    if (strcmp(name, "str") == 0) {
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC1);
        emit_call_c((void*)neut_str_of_int);
        expr_type = 1;
        return;
    }
    if (strcmp(name, "len") == 0) {
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC1);
        if (expr_type == 1) emit_call_c((void*)neut_str_len);
        else emit_call_c((void*)neut_list_len);
        expr_type = 0;
        return;
    }
    if (strcmp(name, "append") == 0) {
        parse_expr(); skip(); if (src[p] == ',') p++;
        emit_push_rax();
        parse_expr(); skip(); if (src[p] == ')') p++;
        emit8(0x48); emit8(0x89); emit8(0xC2);
        emit_pop_rcx();
        emit_call_c((void*)neut_list_append);
        expr_type = 2;
        return;
    }

    int argc = 0;
    skip();
    if (src[p] != ')') {
        while (1) {
            parse_expr();
            emit_push_rax();
            argc++;
            skip();
            if (src[p] == ',') { p++; continue; }
            break;
        }
    }
    if (src[p] == ')') p++;
    for (int i = argc - 1; i >= 0; i--) {
        if (i == 0) emit8(0x59);
        else if (i == 1) emit8(0x5A);
        else if (i == 2) { emit8(0x41); emit8(0x58); }
        else if (i == 3) { emit8(0x41); emit8(0x59); }
        else emit8(0x58);
    }
    for (int i = 0; i < func_count; i++) {
        if (strcmp(funcs[i].name, name) == 0) {
            emit8(0xE8);
            int32_t rel = funcs[i].start - (pos + 4);
            emit32((uint32_t)rel);
            expr_type = 0;
            return;
        }
    }
    printf("Onbekende functie: %s\n", name);
    exit(1);
}

void parse_factor(void) {
    skip();
    if (src[p] == '"' || src[p] == '\'') {
        char quote = src[p++];
        int h = (next_str++) & 4095;
        int i = 0;
        while (src[p] && src[p] != quote && i < 500) {
            if (src[p] == '\\' && src[p + 1] == 'n') { str_data[h][i++] = '\n'; p += 2; }
            else str_data[h][i++] = src[p++];
        }
        str_data[h][i] = 0;
        if (src[p] == quote) p++;
        emit_mov_rax_imm64(h);
        expr_type = 1;
    } else if (src[p] == '[') {
        p++;
        emit_call_c((void*)neut_list_new);
        emit_push_rax();
        skip();
        if (src[p] != ']') {
            while (1) {
                parse_expr();
                emit8(0x48); emit8(0x89); emit8(0xC2);
                emit_pop_rcx();
                emit_call_c((void*)neut_list_append);
                emit_push_rax();
                skip();
                if (src[p] == ',') { p++; continue; }
                break;
            }
        }
        skip(); if (src[p] == ']') p++;
        emit8(0x58);
        expr_type = 2;
    } else if (isdigit((unsigned char)src[p])) {
        int64_t n = 0;
        while (isdigit((unsigned char)src[p])) n = n * 10 + (src[p++] - '0');
        emit_mov_rax_imm64(n);
        expr_type = 0;
    } else if (src[p] == '(') {
        p++; parse_expr(); skip();
        if (src[p] == ')') p++;
    } else if (src[p] == '-') {
        p++; parse_factor();
        emit8(0x48); emit8(0xF7); emit8(0xD8);
        expr_type = 0;
    } else if (isalpha((unsigned char)src[p]) || src[p] == '_') {
        char name[32]; read_name(name); skip();
        if (src[p] == '(') {
            parse_call(name);
        } else if (src[p] == '[') {
            p++;
            load_var_rax(name);
            emit_push_rax();
            parse_expr(); skip();
            if (src[p] == ']') p++;
            emit8(0x48); emit8(0x89); emit8(0xC2);
            emit_pop_rcx();
            emit_call_c((void*)neut_list_get);
            expr_type = 0;
        } else {
            load_var_rax(name);
            expr_type = vars[var_index(name)].type;
        }
    }
}

void parse_term(void) {
    parse_factor();
    int left_type = expr_type;
    while (1) {
        skip(); char op = src[p];
        if (op != '*' && op != '/' && op != '%') break;
        if (src[p + 1] == '=') break;
        p++;
        emit_push_rax();
        parse_factor();
        emit8(0x48); emit8(0x89); emit8(0xC1);
        emit8(0x58);
        if (op == '*') {
            emit8(0x48); emit8(0x0F); emit8(0xAF); emit8(0xC1);
        } else if (op == '/') {
            emit8(0x48); emit8(0x99);
            emit8(0x48); emit8(0xF7); emit8(0xF9);
        } else if (op == '%') {
            emit8(0x48); emit8(0x99);
            emit8(0x48); emit8(0xF7); emit8(0xF9);
            emit8(0x48); emit8(0x89); emit8(0xD0);
        }
        left_type = 0;
    }
    expr_type = left_type;
}

void parse_expr(void) {
    parse_term();
    int left_type = expr_type;
    while (1) {
        skip(); char op = src[p];
        if (op != '+' && op != '-') break;
        if (src[p + 1] == '=') break;
        p++;
        emit_push_rax();
        parse_term();
        if (left_type == 1 && op == '+') {
            emit8(0x48); emit8(0x89); emit8(0xC2);
            emit_pop_rcx();
            emit_call_c((void*)neut_str_concat);
            left_type = 1;
        } else {
            emit8(0x48); emit8(0x89); emit8(0xC1);
            emit8(0x58);
            if (op == '+') { emit8(0x48); emit8(0x01); emit8(0xC8); }
            else { emit8(0x48); emit8(0x29); emit8(0xC8); }
            left_type = 0;
        }
    }
    expr_type = left_type;
}

uint8_t parse_condition(void) {
    parse_expr();
    int left_type = expr_type;
    skip();
    const char* ops[] = {"==", "!=", "<=", ">=", "<", ">"};
    uint8_t false_jcc[] = {0x85, 0x84, 0x8F, 0x8C, 0x8D, 0x8E};
    for (int i = 0; i < 6; i++) {
        size_t len = strlen(ops[i]);
        if (strncmp(&src[p], ops[i], len) == 0) {
            p += (int)len;
            emit_push_rax();
            parse_expr();
            if (left_type == 1 && i < 2) {
                emit8(0x48); emit8(0x89); emit8(0xC2);
                emit_pop_rcx();
                emit_call_c((void*)neut_str_eq);
                emit8(0x48); emit8(0x83); emit8(0xF8); emit8(0x00);
                return (i == 0) ? 0x84 : 0x85;
            }
            emit8(0x48); emit8(0x89); emit8(0xC1);
            emit8(0x58);
            emit8(0x48); emit8(0x39); emit8(0xC8);
            return false_jcc[i];
        }
    }
    emit8(0x48); emit8(0x83); emit8(0xF8); emit8(0x00);
    return 0x84;
}
void parse_statement(int indent) {
    while (src[p] == ' ' || src[p] == '\t') p++;
    char name[32]; read_name(name); skip();

    if (strcmp(name, "int") == 0 || strcmp(name, "let") == 0 || strcmp(name, "var") == 0) {
        read_name(name); skip();
    }

    if (strcmp(name, "if") == 0) {
        uint8_t jcc = parse_condition();
        expect_colon_line();
        int jump_false = emit_jcc(jcc);
        parse_block(indent);
        if (check_else(indent)) {
            int jump_end = emit_jmp();
            patch_jcc(jump_false);
            parse_block(indent);
            patch_jmp(jump_end);
        } else {
            patch_jcc(jump_false);
        }
        return;
    }

    if (strcmp(name, "while") == 0) {
        int loop_start = pos;
        uint8_t jcc = parse_condition();
        expect_colon_line();
        int jump_false = emit_jcc(jcc);
        parse_block(indent);
        emit8(0xE9);
        int32_t back = loop_start - (pos + 4);
        emit32((uint32_t)back);
        patch_jcc(jump_false);
        return;
    }

    if (strcmp(name, "for") == 0) {
        char var[32], kw[32];
        read_name(var); skip();
        read_name(kw); skip();
        read_name(kw); skip();
        if (src[p] == '(') p++;
        skip();

        int save_expr = p;
        int64_t c_start = 0, c_end = 0;
        int is_const_range = 0;
        if (isdigit((unsigned char)src[p])) {
            int64_t n1 = 0;
            while (isdigit((unsigned char)src[p])) n1 = n1 * 10 + (src[p++] - '0');
            skip();
            if (src[p] == ')') {
                p++;
                c_start = 0; c_end = n1; is_const_range = 1;
            } else if (src[p] == ',') {
                p++; skip();
                if (isdigit((unsigned char)src[p])) {
                    int64_t n2 = 0;
                    while (isdigit((unsigned char)src[p])) n2 = n2 * 10 + (src[p++] - '0');
                    skip();
                    if (src[p] == ')') {
                        p++;
                        c_start = n1; c_end = n2; is_const_range = 1;
                    }
                }
            }
        }

        if (is_const_range) {
            expect_colon_line();
            if (try_fold_for_loop(var, c_start, c_end, indent)) {
                return;
            }
            emit_mov_rax_imm64(c_start);
            store_var_rax(var);
            char endname[32];
            sprintf(endname, "__end%d", hidden++);
            emit_mov_rax_imm64(c_end);
            store_var_rax(endname);

            int loop_start = pos;
            load_var_rax(var);
            int off_end = vars[var_index(endname)].offset;
            emit8(0x48); emit8(0x3B); emit8(0x85); emit32((uint32_t)(-off_end));
            int jump_false = emit_jcc(0x8D);
            parse_block(indent);
            int off_var = vars[var_index(var)].offset;
            emit8(0x48); emit8(0xFF); emit8(0x85); emit32((uint32_t)(-off_var));
            emit8(0xE9);
            int32_t back = loop_start - (pos + 4);
            emit32((uint32_t)back);
            patch_jcc(jump_false);
            return;
        }

        p = save_expr;
        char endname[32];
        sprintf(endname, "__end%d", hidden++);
        parse_expr(); skip();
        if (src[p] == ',') {
            p++; store_var_rax(var);
            parse_expr(); store_var_rax(endname);
        } else {
            store_var_rax(endname);
            emit_mov_rax_imm64(0); store_var_rax(var);
        }
        skip(); if (src[p] == ')') p++;
        expect_colon_line();

        int loop_start = pos;
        load_var_rax(var);
        int off_end = vars[var_index(endname)].offset;
        emit8(0x48); emit8(0x3B); emit8(0x85); emit32((uint32_t)(-off_end));
        int jump_false = emit_jcc(0x8D);
        parse_block(indent);
        int off_var = vars[var_index(var)].offset;
        emit8(0x48); emit8(0xFF); emit8(0x85); emit32((uint32_t)(-off_var));
        emit8(0xE9);
        int32_t back = loop_start - (pos + 4);
        emit32((uint32_t)back);
        patch_jcc(jump_false);
        return;
    }

    if (strcmp(name, "def") == 0) {
        char fname[32]; read_name(fname); skip();
        char params[8][32]; int pc = 0;
        if (src[p] == '(') p++;
        skip();
        if (src[p] != ')') {
            while (1) {
                skip(); read_name(params[pc++]); skip();
                if (src[p] == ',') { p++; continue; }
                break;
            }
        }
        if (src[p] == ')') p++;
        expect_colon_line();
        int jump_over = emit_jmp();
        strcpy(funcs[func_count].name, fname);
        funcs[func_count].start = pos;
        funcs[func_count].params = pc;
        func_count++;
        emit_prologue();
        for (int i = 0; i < pc; i++) {
            if (i == 0) { emit8(0x48); emit8(0x89); emit8(0xC8); }
            else if (i == 1) { emit8(0x48); emit8(0x89); emit8(0xD0); }
            else if (i == 2) { emit8(0x4C); emit8(0x89); emit8(0xC0); }
            else if (i == 3) { emit8(0x4C); emit8(0x89); emit8(0xC8); }
            store_var_rax(params[i]);
        }
        parse_block(indent);
        emit_mov_rax_imm64(0);
        emit_return();
        patch_jmp(jump_over);
        return;
    }

    if (strcmp(name, "return") == 0) {
        parse_expr();
        end_line();
        emit_return();
        return;
    }

    if (src[p] == '(') {
        parse_call(name);
        end_line();
        return;
    }

    if (src[p] == '=') {
        p++;
        parse_expr();
        end_line();
        vars[var_index(name)].type = expr_type;
        store_var_rax(name);
        return;
    }

    if (src[p] == '+' && src[p + 1] == '=') {
        p += 2;
        parse_expr();
        end_line();
        emit8(0x48); emit8(0x89); emit8(0xC1);
        load_var_rax(name);
        emit8(0x48); emit8(0x01); emit8(0xC8);
        store_var_rax(name);
        return;
    }
}

void parse_block(int parent_indent) {
    while (1) {
        int indent = peek_indent();
        if (indent <= parent_indent) break;
        parse_statement(indent);
        if (src[p] == '\n') p++;
    }
}

int run_jit_compiler(int argc, char** argv) {
    if (argc < 2) {
        printf("Gebruik: neut_jit.exe <bestand.neut> [--bench]\n");
        return 1;
    }

    int bench_mode = (argc >= 3 && strcmp(argv[2], "--bench") == 0);

    FILE* f = fopen(argv[1], "rb");
    if (!f) {
        printf("Kan bestand niet openen: %s\n", argv[1]);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* buf = (char*)malloc(fsize + 2);
    fread(buf, 1, fsize, f);
    buf[fsize] = '\n';
    buf[fsize + 1] = 0;
    fclose(f);

    if ((unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        src = buf + 3;
    } else {
        src = buf;
    }

    int64_t t_compile_start = neut_time_us();

    emit_prologue();
    parse_block(-1);
    emit_mov_rax_imm64(0);
    emit_return();

    void* exec_mem = VirtualAlloc(NULL, pos, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!exec_mem) {
        printf("VirtualAlloc mislukt!\n");
        return 1;
    }
    memcpy(exec_mem, code, pos);
    FlushInstructionCache(GetCurrentProcess(), exec_mem, pos);

    int64_t t_compile_end = neut_time_us();

    typedef int64_t (*JitMain)(void);
    JitMain fn = (JitMain)exec_mem;

    int64_t t_run_start = neut_time_us();
    fn();
    int64_t t_run_end = neut_time_us();

    if (bench_mode) {
        double compile_ms = (t_compile_end - t_compile_start) / 1000.0;
        double run_ms = (t_run_end - t_run_start) / 1000.0;
        printf("JIT_COMPILE_MS:%.4f|JIT_RUN_MS:%.4f|JIT_TOTAAL_MS:%.4f\n",
               compile_ms, run_ms, compile_ms + run_ms);
    }

    VirtualFree(exec_mem, 0, MEM_RELEASE);
    free(buf);
    return 0;
}