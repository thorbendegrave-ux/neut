#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int get_indent(const char *line) {
    int count = 0;
    while (*line == ' ' || *line == '\t') {
        if (*line == '\t') count += 4;
        else count++;
        line++;
    }
    return count;
}

void pak_argumenten(const char *src, char *dst) {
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

void vertaal_expressie(const char *src, char *dst) {
    int in_str = 0;
    while (*src) {
        if (*src == '"') {
            in_str = !in_str;
            *dst++ = *src++;
            continue;
        }
        if (!in_str) {
            if (strncmp(src, " and ", 5) == 0) { strcpy(dst, " && "); dst += 4; src += 5; continue; }
            if (strncmp(src, " or ", 4) == 0)  { strcpy(dst, " || "); dst += 4; src += 4; continue; }
            if (strncmp(src, "not ", 4) == 0)  { *dst++ = '!'; src += 4; continue; }
            if (strncmp(src, "True", 4) == 0 && !isalnum((unsigned char)*(src+4)))  { *dst++ = '1'; src += 4; continue; }
            if (strncmp(src, "False", 5) == 0 && !isalnum((unsigned char)*(src+5))) { *dst++ = '0'; src += 5; continue; }
        }
        *dst++ = *src++;
    }
    *dst = 0;
}

void schrijf_functie_header(FILE *out, const char *def_line) {
    char *buf = malloc(1024);
    strcpy(buf, def_line + 4);
    char *paren = strchr(buf, '(');
    if (!paren) { free(buf); return; }
    *paren = 0;
    fprintf(out, "long long %s(", buf);

    char *args = paren + 1;
    char *end_paren = strrchr(args, ')');
    if (end_paren) *end_paren = 0;

    char *tok = strtok(args, ",");
    int first = 1;
    while (tok) {
        while (isspace((unsigned char)*tok)) tok++;
        if (strlen(tok) > 0) {
            if (!first) fprintf(out, ", ");
            fprintf(out, "long long %s", tok);
            first = 0;
        }
        tok = strtok(NULL, ",");
    }
    fprintf(out, ") {\n");
    free(buf);
}
void schrijf_3d_module(FILE *out) {
    fprintf(out,
                "#include \"raylib.h\"\n"
        "#include \"raymath.h\"\n"
        "#include \"rlgl.h\"\n"
        "void _draw_cube_ex(float px, float py, float pz, float sx, float sy, float sz, float rx, float ry, float rz, int r, int g, int b) {\n"
        "    rlPushMatrix();\n"
        "    rlTranslatef(px, py, pz);\n"
        "    rlRotatef(rx, 1.0f, 0.0f, 0.0f);\n"
        "    rlRotatef(ry, 0.0f, 1.0f, 0.0f);\n"
        "    rlRotatef(rz, 0.0f, 0.0f, 1.0f);\n"
        "    DrawCube((Vector3){0, 0, 0}, sx, sy, sz, (Color){r, g, b, 255});\n"
        "    DrawCubeWires((Vector3){0, 0, 0}, sx, sy, sz, BLACK);\n"
        "    rlPopMatrix();\n"
        "}\n"
        "Camera3D _cam = {0};\n"
        "float _vy = 0.0f; int _on_ground = 0;\n"
        "int _hit_ok = 0, _hx = 0, _hy = 0, _hz = 0, _px = 0, _py = 0, _pz = 0;\n"
        "float _hash(int x, int z) { int n = x * 374761393 + z * 668265263; n = (n ^ (n >> 13)) * 1274126177; return ((n ^ (n >> 16)) & 0x7fffffff) / (float)0x7fffffff; }\n"
        "float _lerp(float a, float b, float t) { return a + t * (b - a); }\n"
        "float perlin2d(float x, float z) {\n"
        "    int xi = (int)floorf(x), zi = (int)floorf(z);\n"
        "    float xf = x - xi, zf = z - zi;\n"
        "    float u = xf * xf * (3.0f - 2.0f * xf), v = zf * zf * (3.0f - 2.0f * zf);\n"
        "    return _lerp(_lerp(_hash(xi, zi), _hash(xi+1, zi), u), _lerp(_hash(xi, zi+1), _hash(xi+1, zi+1), u), v);\n"
        "}\n"
        "void _init_3d(int w, int h, const char* title) {\n"
        "    InitWindow(w, h, title); SetTargetFPS(120);\n"
        "    _cam.position = (Vector3){ 12.0f, 12.0f, 12.0f };\n"
        "    _cam.target = (Vector3){ 13.0f, 12.0f, 13.0f };\n"
        "    _cam.up = (Vector3){ 0.0f, 1.0f, 0.0f };\n"
        "    _cam.fovy = 70.0f; _cam.projection = CAMERA_PERSPECTIVE;\n"
        "}\n"
        "void fps_mode() { DisableCursor(); }\n"
        "int _solid(long long *w, int sx, int sy, int sz, int x, int y, int z) {\n"
        "    if (x < 0 || x >= sx || y < 0 || y >= sy || z < 0 || z >= sz) return 0;\n"
        "    return *(w + (y * sx * sz) + (z * sx) + x) != 0;\n"
        "}\n"
        "int _box_hit(long long *w, int sx, int sy, int sz, float px, float py, float pz) {\n"
        "    float r = 0.28f, h = 1.6f;\n"
        "    for (int y = (int)floorf(py - h + 0.5f); y <= (int)floorf(py + 0.15f + 0.5f); y++)\n"
        "        for (int z = (int)floorf(pz - r + 0.5f); z <= (int)floorf(pz + r + 0.5f); z++)\n"
        "            for (int x = (int)floorf(px - r + 0.5f); x <= (int)floorf(px + r + 0.5f); x++)\n"
        "                if (_solid(w, sx, sy, sz, x, y, z)) return 1;\n"
        "    return 0;\n"
        "}\n"
        "void update_player(long long *w, int sx, int sy, int sz) {\n"
        "    Vector3 oldP = _cam.position;\n"
        "    UpdateCamera(&_cam, CAMERA_FIRST_PERSON);\n"
        "    Vector3 look = Vector3Subtract(_cam.target, _cam.position);\n"
        "    float nx = _cam.position.x, nz = _cam.position.z, ny = oldP.y;\n"
        "    if (_box_hit(w, sx, sy, sz, nx, ny, oldP.z)) nx = oldP.x;\n"
        "    if (_box_hit(w, sx, sy, sz, nx, ny, nz)) nz = oldP.z;\n"
        "    if (IsKeyPressed(KEY_SPACE) && _on_ground == 1) { _vy = 0.11f; _on_ground = 0; }\n"
        "    _vy -= 0.0035f; if (_vy < -0.18f) _vy = -0.18f; ny += _vy;\n"
        "    if (_box_hit(w, sx, sy, sz, nx, ny, nz)) { if (_vy < 0.0f) _on_ground = 1; ny = oldP.y; _vy = 0.0f; } else { _on_ground = 0; }\n"
        "    _cam.position = (Vector3){ nx, ny, nz };\n"
        "    _cam.target = Vector3Add(_cam.position, look);\n"
        "}\n"
        "void raycast_block(long long *w, int sx, int sy, int sz, float dist) {\n"
        "    _hit_ok = 0; Vector3 dir = Vector3Normalize(Vector3Subtract(_cam.target, _cam.position));\n"
        "    int lx = (int)roundf(_cam.position.x), ly = (int)roundf(_cam.position.y), lz = (int)roundf(_cam.position.z);\n"
        "    for (float d = 0.2f; d <= dist; d += 0.05f) {\n"
        "        int bx = (int)roundf(_cam.position.x + dir.x * d);\n"
        "        int by = (int)roundf(_cam.position.y + dir.y * d);\n"
        "        int bz = (int)roundf(_cam.position.z + dir.z * d);\n"
        "        if (_solid(w, sx, sy, sz, bx, by, bz)) {\n"
        "            _hit_ok = 1; _hx = bx; _hy = by; _hz = bz; _px = lx; _py = ly; _pz = lz; return;\n"
        "        }\n"
        "        lx = bx; ly = by; lz = bz;\n"
        "    }\n"
        "}\n"
        "int hit_found() { return _hit_ok; }\n"
        "int hit_x() { return _hx; } int hit_y() { return _hy; } int hit_z() { return _hz; }\n"
        "int place_x() { return _px; } int place_y() { return _py; } int place_z() { return _pz; }\n"
        "int player_inside(int bx, int by, int bz) {\n"
        "    float r = 0.28f, h = 1.6f;\n"
        "    return (bx == (int)roundf(_cam.position.x) && bz == (int)roundf(_cam.position.z) && (by >= (int)floorf(_cam.position.y - h + 0.5f) && by <= (int)floorf(_cam.position.y + 0.15f + 0.5f)));\n"
        "}\n"
        "void draw_crosshair() { int cx = GetScreenWidth()/2, cy = GetScreenHeight()/2; DrawLine(cx-10, cy, cx+10, cy, WHITE); DrawLine(cx, cy-10, cx, cy+10, WHITE); }\n"
    );
}
void schrijf_3d_object(FILE *out, const char *args, int is_sphere) {
    char px[64]="0", py[64]="0", pz[64]="0";
    char sx[64]="1", sy[64]="1", sz[64]="1";
    char rx[64]="0", ry[64]="0", rz[64]="0";
    char cr[64]="46", cg[64]="204", cb[64]="113";

    if (strstr(args, "position") || strstr(args, "size") || strstr(args, "rotation") || strstr(args, "color")) {
        const char *p;
        if ((p = strstr(args, "position"))) { p = strchr(p, '('); if (p) sscanf(p+1, "%63[^,],%63[^,],%63[^)]", px, py, pz); }
        if ((p = strstr(args, "size")))     { p = strchr(p, '('); if (p) sscanf(p+1, "%63[^,],%63[^,],%63[^)]", sx, sy, sz); }
        if ((p = strstr(args, "rotation"))) { p = strchr(p, '('); if (p) sscanf(p+1, "%63[^,],%63[^,],%63[^)]", rx, ry, rz); }
        if ((p = strstr(args, "color")))    { p = strchr(p, '('); if (p) sscanf(p+1, "%63[^,],%63[^,],%63[^)]", cr, cg, cb); }
        if (is_sphere) {
            fprintf(out, "    DrawSphere((Vector3){%s, %s, %s}, %s, (Color){(int)(%s), (int)(%s), (int)(%s), 255});\n", px, py, pz, sx, cr, cg, cb);
        } else {
            fprintf(out, "    _draw_cube_ex(%s, %s, %s, %s, %s, %s, %s, %s, %s, (int)(%s), (int)(%s), (int)(%s));\n", px, py, pz, sx, sy, sz, rx, ry, rz, cr, cg, cb);
        }
    } else {
        if (is_sphere) {
            fprintf(out, "    { float _a[] = {%s}; DrawSphere((Vector3){*_a, *(_a+1), *(_a+2)}, *(_a+3), (Color){(int)*(_a+4), (int)*(_a+5), (int)*(_a+6), 255}); }\n", args);
        } else {
            fprintf(out, "    { float _a[] = {%s}; _draw_cube_ex(*_a, *(_a+1), *(_a+2), *(_a+3), *(_a+4), *(_a+5), 0, 0, 0, (int)*(_a+6), (int)*(_a+7), (int)*(_a+8)); }\n", args);
        }
    }
}

void verwerk_regel(FILE *out, char *clean_line, int indent, int *indent_stack, int *stack_top, int *loop_id) {
    char *expr = malloc(2048);
    char *args = malloc(2048);
    vertaal_expressie(clean_line, expr);

    if (strncmp(expr, "let ", 4) == 0) fprintf(out, "    long long %s;\n", expr + 4);
    else if (strncmp(expr, "float ", 6) == 0) fprintf(out, "    double %s;\n", expr + 6);
    else if (strncmp(expr, "str ", 4) == 0) {
        char *eq = strchr(expr + 4, '=');
        if (eq) {
            *eq = 0;
            char *var = expr + 4;
            while (isspace((unsigned char)*var)) var++;
            char *end = var + strlen(var) - 1;
            while (end > var && isspace((unsigned char)*end)) *end-- = 0;
            fprintf(out, "    char %s = %s;\n", var, eq + 1);
        } else {
            fprintf(out, "    char %s = \"\";\n", expr + 4);
        }
    }
    else if (strncmp(expr, "list ", 5) == 0) {
        char *eq = strchr(expr + 5, '=');
        if (eq) {
            *eq = 0;
            char *val = eq + 1;
            while (isspace((unsigned char)*val)) val++;
            if (*val == '{') {
                fprintf(out, "    long long %s[] = %s;\n", expr + 5, val);
            } else {
                fprintf(out, "    long long *%s = calloc((size_t)(%s), sizeof(long long));\n", expr + 5, val);
            }
        }
    }
    else if (strncmp(expr, "input_num", 9) == 0 && (*(expr + 9) == ' ' || *(expr + 9) == '(')) {
        pak_argumenten(expr + 9, args);
        fprintf(out, "    scanf(\"%%lld\", &(%s));\n", args);
    }
    else if (strncmp(expr, "input_str", 9) == 0 && (*(expr + 9) == ' ' || *(expr + 9) == '(')) {
        pak_argumenten(expr + 9, args);
        fprintf(out, "    scanf(\"%%255s\", %s);\n", args);
    }
    else if (strncmp(expr, "print_str", 9) == 0 && (*(expr + 9) == ' ' || *(expr + 9) == '(')) {
        pak_argumenten(expr + 9, args);
        fprintf(out, "    printf(\"%%s\\n\", %s);\n", args);
    }
    else if (strncmp(expr, "print", 5) == 0 && (*(expr + 5) == ' ' || *(expr + 5) == '(')) {
        pak_argumenten(expr + 5, args);
        if (*args == '"') fprintf(out, "    printf(\"%%s\\n\", %s);\n", args);
        else fprintf(out, "    printf(\"%%g\\n\", (double)(%s));\n", args);
    }
    else if (strncmp(expr, "for ", 4) == 0 && strstr(expr, " in range(")) {
        char *var = malloc(128);
        char *args_r = malloc(512);
        char *in_pos = strstr(expr, " in range(");
        strncpy(var, expr + 4, in_pos - (expr + 4));
        *(var + (in_pos - (expr + 4))) = 0;
        pak_argumenten(in_pos + 9, args_r);

        char *c1 = strchr(args_r, ',');
        if (!c1) {
            fprintf(out, "    for (long long %s = 0; %s < (%s); %s++) {\n", var, var, args_r, var);
        } else {
            *c1 = 0;
            char *c2 = strchr(c1 + 1, ',');
            if (!c2) {
                fprintf(out, "    for (long long %s = (%s); %s < (%s); %s++) {\n", var, args_r, var, c1 + 1, var);
            } else {
                *c2 = 0;
                fprintf(out, "    for (long long %s = (%s); %s < (%s); %s += (%s)) {\n", var, args_r, var, c1 + 1, var, c2 + 1);
            }
        }
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
        free(var); free(args_r);
    }
    else if (strncmp(expr, "for ", 4) == 0 && strstr(expr, " in ") && strstr(expr, "..")) {
        char *var = malloc(128);
        char *start = malloc(256);
        char *stop = malloc(256);
        char *in_pos = strstr(expr, " in ");
        char *dots = strstr(expr, "..");
        strncpy(var, expr + 4, in_pos - (expr + 4));
        *(var + (in_pos - (expr + 4))) = 0;
        strncpy(start, in_pos + 4, dots - (in_pos + 4));
        *(start + (dots - (in_pos + 4))) = 0;
        strcpy(stop, dots + 2);
        fprintf(out, "    for (long long %s = (%s); %s < (%s); %s++) {\n", var, start, var, stop, var);
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
        free(var); free(start); free(stop);
    }
    else if (strncmp(expr, "repeat ", 7) == 0) {
        fprintf(out, "    for (long long _i%d = 0; _i%d < (long long)(%s); _i%d++) {\n", *loop_id, *loop_id, expr + 7, *loop_id);
        (*loop_id)++; (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strncmp(expr, "while ", 6) == 0) {
        fprintf(out, "    while (%s) {\n", expr + 6);
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strncmp(expr, "if ", 3) == 0) {
        fprintf(out, "    if (%s) {\n", expr + 3);
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strncmp(expr, "elif ", 5) == 0) {
        fprintf(out, "    else if (%s) {\n", expr + 5);
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strcmp(expr, "else") == 0) {
        fprintf(out, "    else {\n");
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strncmp(expr, "window_3d", 9) == 0 && (*(expr + 9) == ' ' || *(expr + 9) == '(')) {
        pak_argumenten(expr + 9, args);
        fprintf(out, "    _init_3d(%s);\n", args);
    }
    else if (strcmp(expr, "game_loop") == 0) {
        fprintf(out, "    while (!WindowShouldClose()) {\n");
        (*stack_top)++; *(indent_stack + *stack_top) = indent + 4;
    }
    else if (strncmp(expr, "begin_3d", 8) == 0 && (*(expr + 8) == ' ' || *(expr + 8) == '(')) {
        pak_argumenten(expr + 8, args);
        fprintf(out, "    BeginDrawing(); ClearBackground((Color){%s, 255}); BeginMode3D(_cam);\n", args);
    }
    else if (strcmp(expr, "end_3d") == 0 || strcmp(expr, "end_3d()") == 0) {
        fprintf(out, "    EndMode3D(); draw_crosshair(); DrawFPS(10, 10); EndDrawing();\n");
    }
    else if (strncmp(expr, "hud_text", 8) == 0 && (*(expr + 8) == ' ' || *(expr + 8) == '(')) {
        pak_argumenten(expr + 8, args);
        fprintf(out, "    DrawText(%s, WHITE);\n", args);
    }
    else if (strncmp(expr, "camera_pos", 10) == 0 && (*(expr + 10) == ' ' || *(expr + 10) == '(')) {
        pak_argumenten(expr + 10, args);
        fprintf(out, "    _cam.position = (Vector3){%s};\n", args);
    }
    else if (strncmp(expr, "camera_target", 13) == 0 && (*(expr + 13) == ' ' || *(expr + 13) == '(')) {
        pak_argumenten(expr + 13, args);
        fprintf(out, "    _cam.target = (Vector3){%s};\n", args);
    }
    else if (strncmp(expr, "grid", 4) == 0 && (*(expr + 4) == ' ' || *(expr + 4) == '(')) {
        pak_argumenten(expr + 4, args);
        fprintf(out, "    DrawGrid(%s);\n", args);
    }
    else if (strncmp(expr, "cube", 4) == 0 && (*(expr + 4) == ' ' || *(expr + 4) == '(')) {
        pak_argumenten(expr + 4, args);
        schrijf_3d_object(out, args, 0);
    }
    else if (strncmp(expr, "sphere", 6) == 0 && (*(expr + 6) == ' ' || *(expr + 6) == '(')) {
        pak_argumenten(expr + 6, args);
        schrijf_3d_object(out, args, 1);
    }
    else {
        fprintf(out, "    %s;\n", expr);
    }
    free(expr);
    free(args);
}
int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Neut v4.5 - Gebruik: neut <bestand.neut> [-o uitvoer.exe]\n");
        return 1;
    }

    const char *out_exe = ".temp_neut.exe";
    int keep_exe = 0;

    if (argc >= 4 && strcmp(*(argv + 2), "-o") == 0) {
        out_exe = *(argv + 3);
        keep_exe = 1;
    }

    FILE *in = fopen(*(argv + 1), "r");
    if (!in) {
        perror("Kan Neut-bestand niet openen");
        return 1;
    }

    FILE *out = fopen(".temp_neut.c", "w");
    fprintf(out,
        "#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include <math.h>\n#include <time.h>\n"
        "long long random_range(long long min, long long max) { return min + rand() %% (max - min + 1); }\n"
    );

    char *raw_line = malloc(2048);
    int use_3d = 0;

    while (fgets(raw_line, 2048, in)) {
        if (strstr(raw_line, "import 3d")) {
            use_3d = 1;
            schrijf_3d_module(out);
            break;
        }
    }
    rewind(in);

    int *indent_stack = calloc(128, sizeof(int));
    int stack_top = 0;
    int loop_id = 0;
    int in_func = 0;

    while (fgets(raw_line, 2048, in)) {
        raw_line[strcspn(raw_line, "\r\n")] = 0;
        int indent = get_indent(raw_line);
        char *line = raw_line;
        while (*line == ' ' || *line == '\t') line++;
        if (strlen(line) == 0 || *line == '#') continue;

        int len = strlen(line);
        if (len > 0 && *(line + len - 1) == ':') *(line + len - 1) = 0;

        if (strncmp(line, "def ", 4) == 0) {
            while (stack_top > 0) { fprintf(out, "}\n"); stack_top--; }
            schrijf_functie_header(out, line);
            in_func = 1;
            stack_top = 1;
            *(indent_stack + 1) = indent + 4;
            continue;
        }

        if (in_func) {
            if (indent == 0) {
                while (stack_top > 0) { fprintf(out, "}\n"); stack_top--; }
                in_func = 0;
            } else {
                while (stack_top > 1 && indent < *(indent_stack + stack_top)) {
                    fprintf(out, "    }\n");
                    stack_top--;
                }
                verwerk_regel(out, line, indent, indent_stack, &stack_top, &loop_id);
            }
        }
    }
    while (stack_top > 0) { fprintf(out, "}\n"); stack_top--; }
    rewind(in);

    fprintf(out, "\nint main() {\n    srand(time(NULL));\n");
    stack_top = 0;
    in_func = 0;

    while (fgets(raw_line, 2048, in)) {
        raw_line[strcspn(raw_line, "\r\n")] = 0;
        int indent = get_indent(raw_line);
        char *line = raw_line;
        while (*line == ' ' || *line == '\t') line++;
        if (strlen(line) == 0 || *line == '#') continue;

        int len = strlen(line);
        if (len > 0 && *(line + len - 1) == ':') *(line + len - 1) = 0;

        if (strncmp(line, "def ", 4) == 0) {
            in_func = 1;
            continue;
        }
        if (in_func) {
            if (indent == 0) in_func = 0;
            else continue;
        }

        while (stack_top > 0 && indent < *(indent_stack + stack_top)) {
            fprintf(out, "    }\n");
            stack_top--;
        }

        if (strcmp(line, "import 3d") == 0) continue;
        verwerk_regel(out, line, indent, indent_stack, &stack_top, &loop_id);
    }

    while (stack_top > 0) { fprintf(out, "    }\n"); stack_top--; }
    if (use_3d) fprintf(out, "    CloseWindow();\n");
    fprintf(out, "    return 0;\n}\n");

    free(raw_line); free(indent_stack); fclose(in); fclose(out);

    char cmd[2048];
    if (use_3d) {
        snprintf(cmd, sizeof(cmd), "gcc -O3 -march=native -I. -L. -I\"%LOCALAPPDATA%\\Neut\\sdk\" -L\"%LOCALAPPDATA%\\Neut\\sdk\" -Isdk -Lsdk .temp_neut.c -lraylib -lopengl32 -lgdi32 -lwinmm -o \"%s\"", out_exe);
    } else {
        snprintf(cmd, sizeof(cmd), "gcc -O3 -march=native .temp_neut.c -o \"%s\"", out_exe);
    }

    int status = system(cmd);
    remove(".temp_neut.c");

    if (status == 0) {
        if (keep_exe) {
            printf("[Neut] Succesvol gebouwd: %s\n", out_exe);
        } else {
            system(out_exe);
            remove(out_exe);
        }
    } else {
        printf("[Neut Fout] Controleer je code.\n");
    }
    return 0;
}
