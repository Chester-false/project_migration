//
//  main.c
//  PBR
//
//  Created by Chester on 2026/1/13.
//

//
//  main.c
//  TheRayAndCamera
//
//  Created by Chester on 2026/1/12.
//

//
//  main.c
//  TheRayAndCamera_StackVersion
//  (已修复：移除指针和 Malloc，使用栈内存，逻辑更稳健)
//

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>

// 防止极小值拖慢 CPU（通常在 main 开头加）
    #ifdef __APPLE__
    #include <fenv.h>
    // Mac 有时需要特定的 flag，但通常 -O3 就够了
    #else
    #include <xmmintrin.h>
    // 告诉 CPU：遇到极小的数，直接当成 0 处理，别纠结
    //_mm_setcsr(_mm_getcsr() | 0x8040);
    #endif

// --- 1. 向量定义 (去掉了指针，直接存值) ---
// 这样变量直接活在栈(Stack)上，用完即焚，无需管理，极快且安全。
typedef struct {
    double x, y, z;
} vec3;

// 返回一个 [0.0, 1.0) 之间的随机实数
double random_double(void) {
    // rand() 返回 0 到 RAND_MAX 之间的整数
    return rand() / (RAND_MAX + 1.0);
}

// 初始化 (直接返回结构体)
vec3 v3_init(double x, double y, double z) {
    vec3 v = {x, y, z};
    return v;
}

vec3 v3_add(vec3 u, vec3 v) {
    return v3_init(u.x + v.x, u.y + v.y, u.z + v.z);
}

vec3 v3_sub(vec3 u, vec3 v) {
    return v3_init(u.x - v.x, u.y - v.y, u.z - v.z);
}

vec3 v3_scale(vec3 u, double t) {
    return v3_init(u.x * t, u.y * t, u.z * t);
}

double v3_dot(vec3 u, vec3 v) {
    return u.x * v.x + u.y * v.y + u.z * v.z;
}

double v3_length(vec3 v) {
    return sqrt(v3_dot(v, v));
}

vec3 v3_unit_vector(vec3 v) {
    return v3_scale(v, 1.0 / v3_length(v));
}

vec3 v3_mul(vec3 v, vec3 u) {
    return v3_init(u.x * v.x, u.y * v.y, u.z * v.z);
}

// uv: 入射光单位向量
// n:  法线单位向量
// etai_over_etat: 折射率之比 (n1 / n2)
vec3 v3_refract(vec3 uv, vec3 n, double etai_over_etat) {
    double cos_theta = fmin(v3_dot(v3_scale(uv, -1.0), n), 1.0);
    
    // 分解为垂直和平行两个分量
    vec3 r_out_perp = v3_scale(v3_add(uv, v3_scale(n, cos_theta)), etai_over_etat);
    double r_out_parallel_len = -sqrt(fabs(1.0 - v3_dot(r_out_perp, r_out_perp)));
    vec3 r_out_parallel = v3_scale(n, r_out_parallel_len);
    
    return v3_add(r_out_perp, r_out_parallel);
}

void write_color(vec3 pixel_color, int samples_per_pixel) {
    double scale = 1.0 / samples_per_pixel;
    double r = pixel_color.x * scale;
    double g = pixel_color.y * scale;
    double b = pixel_color.z * scale;
    
    r = sqrt(r);
    g = sqrt(g);
    b = sqrt(b);
    
    int ir = (int)(256 * (r > 0.999 ? 0.999 : r));
    int ig = (int)(256 * (g > 0.999 ? 0.999 : g));
    int ib = (int)(256 * (b > 0.999 ? 0.999 : b));
    
    printf("%d %d %d\n", ir, ig, ib);
}

// --- 2. 射线定义 ---
typedef struct {
    vec3 orig;
    vec3 dir;
} ray;

ray ray_init(vec3 origin, vec3 direction) {
    ray r = {origin, direction};
    return r;
}

vec3 ray_at(ray r, double t) {
    return v3_add(r.orig, v3_scale(r.dir, t));
}

// --- 3. 业务逻辑 ---

// 计算天空颜色
/*
vec3 ray_color(ray r) {
    vec3 unit_direction = v3_unit_vector(r.dir);
    double t = 0.5 * (unit_direction.y + 1.0);
    
    vec3 white = v3_init(1.0, 1.0, 1.0);
    vec3 blue  = v3_init(0.5, 0.7, 1.0);
    
    return v3_add(v3_scale(white, 1.0 - t), v3_scale(blue, t));
}
*/




// 材质类型枚举
typedef enum {
    MAT_LAMBERTIAN, // 漫反射 (你的旧球)
    MAT_METAL,      // 金属 (新球)
    MAT_DIELECTRIC, // 电介质（玻璃/水）
} material_type;

// 材质数据
typedef struct {
    material_type type;
    vec3 albedo;    // 颜色 (本色)
    double fuzz;    // 模糊度 (0=完美镜面, 1=磨砂金属)
    double ir;      // 折射率
} material;

typedef struct {
    vec3 center;
    double radius;
    material mat;
} sphere;

typedef struct {
    vec3 p;       // 撞击点坐标 (Point)
    vec3 normal;  // 撞击点法线 (Normal)
    double t;     // 撞击时刻 (Time)
    bool front_face; // 光线是从外面打进去，还是从里面打出来的？
    material mat; // 材质
} hit_record;

// 简单的判别式检查
double hit_sphere(double A, double B, double C) {
    double discriminant = B * B - 4 * A * C;
    // 如果 Delta > 0，说明有两个交点（穿透）
    // 如果 Delta = 0，说明相切
    // 如果 Delta < 0，说明没打中
    
    if (discriminant >= 0){
        return (-1.0 * B - sqrt(discriminant)) / (2.0 * A);
    }
    else {
        return -1.0;
    }
}

// 简单的判别式检查
bool hit_sphere_record(ray r, sphere s, double t_min, double t_max, hit_record *rec) {
    vec3 oc = v3_sub(r.orig, s.center);
    double A = v3_dot(r.dir, r.dir);
    double B = 2.0 * v3_dot(oc, r.dir);
    double C = v3_dot(oc, oc) - s.radius * s.radius;
    double discriminant = B * B - 4 * A * C;
    
    if (discriminant >= 0){
        double t = (-1.0 * B - sqrt(discriminant)) / (2.0 * A);
        if (t < t_min || t > t_max){
            t = (-1.0 * B + sqrt(discriminant)) / (2.0 * A);
            if (t >= t_min && t <= t_max){
                rec->t = t;
            }
            else{
                return false;
            }
        }
        else{
            rec->t = t;
        }
        
        rec->p = v3_add(r.orig,v3_scale(r.dir, rec->t));
        vec3 outward_normal = v3_sub(rec->p,s.center);
        if (s.radius < 0) {
            outward_normal = v3_scale(outward_normal, -1.0); // 如果半径是负的，把法线反过来！
        }
        rec->normal = v3_unit_vector(outward_normal);
        // 确保 normal 始终指向光线来的方向（为了后续着色计算方便）
        rec->front_face = v3_dot(r.dir, rec->normal) < 0;
        // 如果是从里面撞击，法线要翻转，指回内部
        rec->normal = rec->front_face ? rec->normal : v3_scale(rec->normal, -1.0);
        
        return true;
        
    }
    else {
        return false;
    }
}

// 只要有一个球撞到了，就返回 true，并把最近那个球的信息填进 rec
bool hit_world(ray r, sphere* world, int world_size, double t_min, double t_max, hit_record *rec){
    double closest_so_far = 99999.;
    bool flag = false;
    for (int i = 0; i < world_size; i++){
        if (hit_sphere_record(r, world[i], t_min, closest_so_far, rec) == true){
            closest_so_far = rec->t;
            flag = true;
            rec->mat = world[i].mat;
        }
    }
    return flag;
}

// 生成单位球内的随机向量
// 算法：在一个立方体里随机取点，如果在球外就重来 (Rejection Method)
vec3 random_in_unit_sphere(void) {
    while (true) {
        // 生成 x,y,z 在 -1 到 1 之间的向量
        vec3 p = v3_init(random_double() * 2.0 - 1.0,
                         random_double() * 2.0 - 1.0,
                         random_double() * 2.0 - 1.0);
        // 如果长度平方 >= 1，说明在球外，重来
        if (v3_dot(p, p) >= 1.0) continue;
        return p;
    }
}

bool scatter(
    ray r_in,               // 入射光
    hit_record rec,         // 撞击点信息 (法线, P)
    material mat,           // 撞击点的材质
    vec3 *attenuation,      // [输出] 能量衰减 (颜色)
    ray *scattered          // [输出] 散射出的新光线
);

// 增加 depth 参数，防止无限递归
vec3 ray_color(ray r, sphere* world, int world_size, int depth) {
    hit_record rec;

    // 0. 递归出口：弹射次数用完了，不再贡献光线（返回黑色）
    if (depth <= 0) {
        return v3_init(0, 0, 0);
    }

    // 1. 撞击测试
    // 注意：t_min 使用 0.001 避免“暗斑” (Shadow Acne)
    if (hit_world(r, world, world_size, 0.001, INFINITY, &rec)) {
        
        ray scattered;
        vec3 attenuation;
        
        if (depth > 0 && scatter(r, rec, rec.mat, &attenuation, &scattered)){
            
            vec3 bounced_color = ray_color(scattered, world, world_size, depth - 1);
            // 返回：反射率 * 下一级颜色 (对应分量相乘)
            return v3_mul(attenuation, bounced_color);
        }
        return v3_init(0, 0, 0);
    }

    // 2. 没撞到，返回天空颜色 (背景光)
    vec3 unit_direction = v3_unit_vector(r.dir);
    double t = 0.5 * (unit_direction.y + 1.0);
    vec3 white = v3_init(1.0, 1.0, 1.0);
    vec3 blue  = v3_init(0.5, 0.7, 1.0);
    return v3_add(v3_scale(white, 1.0 - t), v3_scale(blue, t));
}



bool scatter(
    ray r_in,               // 入射光
    hit_record rec,         // 撞击点信息 (法线, P)
    material mat,           // 撞击点的材质
    vec3 *attenuation,      // [输出] 能量衰减 (颜色)
    ray *scattered          // [输出] 散射出的新光线
)
{
    if (mat.type == MAT_LAMBERTIAN){
        // --- 漫反射核心逻辑 ---
        
        // A. 计算随机反射目标点 (Target = P + N + S)
        vec3 target = v3_add(rec.p, rec.normal);
        vec3 random_vec = random_in_unit_sphere();
        target = v3_add(target, random_vec);
        
        // B. 生成反弹光线 (Origin = P, Direction = Target - P)
        // 简化一下：Target - P 其实就是 (P + N + S) - P = N + S
        vec3 new_dir = v3_sub(target, rec.p);
        *scattered = ray_init(rec.p, new_dir);
        
        // C. 递归计算颜色，并乘以当前物体的反射率 (假设是 0.5 的灰色)
        *attenuation = mat.albedo; // 灰色，吸收一半光线
        return true;
    }
    else if (mat.type == MAT_METAL){
        vec3 unit_in = v3_unit_vector(r_in.dir);
        vec3 reflected = v3_sub(r_in.dir, v3_scale(v3_scale(rec.normal, v3_dot(unit_in, rec.normal)), 2));
        
        vec3 fuzz_vec = v3_scale(random_in_unit_sphere(), mat.fuzz);
        vec3 scattered_dir = v3_unit_vector(v3_add(reflected, fuzz_vec));
        *scattered = ray_init(rec.p, scattered_dir);
        *attenuation = mat.albedo;
        return (v3_dot(scattered->dir, rec.normal) > 0);
    }
    else if (mat.type == MAT_DIELECTRIC) {
        *attenuation = v3_init(1.0, 1.0, 1.0); // 玻璃通常不吸收光，是全白的
        double refraction_ratio = rec.front_face ? (1.0 / mat.ir) : mat.ir;

        vec3 unit_direction = v3_unit_vector(r_in.dir);
        
        // 1. 检查是否发生全内反射 (Total Internal Reflection)
        double cos_theta = fmin(v3_dot(v3_scale(unit_direction, -1.0), rec.normal), 1.0);
        double sin_theta = sqrt(1.0 - cos_theta * cos_theta);
        
        bool cannot_refract = (refraction_ratio * sin_theta) > 1.0;
        
        vec3 direction;
        
        // 2. 菲涅尔效应 (Schlick Approximation)
        // 即使能折射，如果在很斜的角度，也倾向于反射
        // 这里需要你自己实现 reflectance 函数，或者直接写在里面：
        double r0 = (1 - refraction_ratio) / (1 + refraction_ratio);
        r0 = r0 * r0;
        double schlick_prob = r0 + (1-r0)*pow((1 - cos_theta), 5);
        
        // 为了简化，你可以先暂时不写 Schlick，只写 cannot_refract
        // 但加上 Schlick 会真实很多
        
        if (cannot_refract || schlick_prob > random_double() ) {
            // 必须反射
            direction = v3_sub(unit_direction, v3_scale(rec.normal, 2.0 * v3_dot(unit_direction, rec.normal))); // Reflect
        } else {
            // 可以折射
            direction = v3_refract(unit_direction, rec.normal, refraction_ratio);
        }

        *scattered = ray_init(rec.p, direction);
        return true;
    }
    return false;
}




int main(int argc, const char * argv[]) {

    // 防止极小值拖慢 CPU（通常在 main 开头加）
    #ifdef __APPLE__
    //#include <fenv.h>
    // Mac 有时需要特定的 flag，但通常 -O3 就够了
    #else
    //#include <xmmintrin.h>
    // 告诉 CPU：遇到极小的数，直接当成 0 处理，别纠结
    _mm_setcsr(_mm_getcsr() | 0x8040);
    #endif
    
    sphere world[4];
    world[0] = (sphere){v3_init(-0.3,     0,-1.3), 0.3, {MAT_METAL, v3_init(0.7, 0.6, 0.5), 0.3, 0.0}};
    world[1] = (sphere){v3_init(0, -100.3,-1), 100, {MAT_LAMBERTIAN, v3_init(0.5, 0.5, 0.5), 0.0}};
    world[2] = (sphere){v3_init(0,     0,-1), 0.3,   {MAT_DIELECTRIC, v3_init(1, 1, 1), 0.0, 1.5}};
    world[3] = (sphere){v3_init(0,     0,-1), -0.27, {MAT_DIELECTRIC, v3_init(1, 1, 1), 0.0, 1.5}};
    // 1. 图像参数
    const double aspect_ratio = 16.0 / 9.0;
    const int image_width = 400;
    const int image_height =(int)(image_width / aspect_ratio);

    printf("P3\n%d %d\n255\n", image_width, image_height);

    // 2. 相机参数
    double viewport_height = 2.0;
    double viewport_width = aspect_ratio * viewport_height;
    double focal_length = 1.0;

    vec3 origin = v3_init(0, 0, 0);
    vec3 horizontal = v3_init(viewport_width, 0, 0);
    vec3 vertical = v3_init(0, viewport_height, 0);
    
    // 左下角计算
    vec3 lower_left_corner = origin;
    lower_left_corner = v3_sub(lower_left_corner, v3_scale(horizontal, 0.5));
    lower_left_corner = v3_sub(lower_left_corner, v3_scale(vertical, 0.5));
    lower_left_corner = v3_sub(lower_left_corner, v3_init(0, 0, focal_length));

    // 球体参数：位置 (0, 0, -2)，半径 1
    vec3 sphere_center = v3_init(0, 0, -2);
    double R = 1;
    
    int samples_per_pixel = 1000;//采样数
    
    // 3. 渲染循环
    const int max_depth = 50;
    
    for (int j = image_height - 1; j >= 0; --j) {
        fprintf(stderr, "\rScanlines remaining: %3d", j);
        fflush(stderr);

        for (int i = 0; i < image_width; ++i) {
            
            vec3 pixel_color = v3_init(0, 0, 0);
            for (int s = 0; s < samples_per_pixel; s++){
                double u = ((double)i + random_double()) / (image_width - 1);
                double v = ((double)j + random_double()) / (image_height - 1);
                
                // 计算射线方向
                // target = corner + u*hori + v*vert
                vec3 target = lower_left_corner;
                target = v3_add(target, v3_scale(horizontal, u));
                target = v3_add(target, v3_scale(vertical, v));
                
                vec3 direction = v3_sub(target, origin);
                ray r = ray_init(origin, direction);
                
                vec3 sky = ray_color(r, world, 4, max_depth);
                pixel_color = v3_add(pixel_color, sky);
            }
            write_color(pixel_color, samples_per_pixel);
        }
    }

    fprintf(stderr, "\nDone.\n");
    return 0;
}
