// A tiny ray tracer. It draws three spheres on a floor and saves image.bmp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <vector>

// ---------- 1. Vectors: used for points, directions and colours ----------
struct Vec3 {
    double x, y, z;
};

Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3 operator*(Vec3 a, double s) { return { a.x * s, a.y * s, a.z * s }; }

// The dot product tells us how much two directions point the same way.
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Make a vector have length 1, keeping its direction.
Vec3 normalize(Vec3 v) { return v * (1.0 / std::sqrt(dot(v, v))); }

// ---------- 2. Spheres ----------
struct Sphere {
    Vec3 center;
    double radius;
    Vec3 color;  // red, green, blue, each from 0 to 1
};

// Does the ray (start + t * dir) hit the sphere?
// Returns the distance t to the hit, or -1 if it misses.
// dir must have length 1.
double hitSphere(const Sphere& s, Vec3 start, Vec3 dir) {
    Vec3 oc = start - s.center;
    double b = dot(oc, dir);
    double c = dot(oc, oc) - s.radius * s.radius;
    double discriminant = b * b - c;
    if (discriminant < 0) return -1;  // missed

    double t = -b - std::sqrt(discriminant);  // nearest hit
    return t > 0.001 ? t : -1;                // ignore hits behind us
}

// ---------- 3. Tracing one ray ----------
Vec3 trace(Vec3 start, Vec3 dir, const std::vector<Sphere>& spheres) {
    // Find the closest sphere that the ray hits.
    const Sphere* closest = nullptr;
    double closestT = 1e30;
    for (const Sphere& s : spheres) {
        double t = hitSphere(s, start, dir);
        if (t > 0 && t < closestT) {
            closestT = t;
            closest = &s;
        }
    }

    // Nothing hit: draw the sky (white near the horizon, blue higher up).
    if (closest == nullptr) {
        double a = std::max(0.0, dir.y);
        return Vec3{ 1.0, 1.0, 1.0 } * (1 - a) + Vec3{ 0.4, 0.6, 1.0 } * a;
    }

    // ---------- 4. Lighting and shadows ----------
    Vec3 point = start + dir * closestT;
    Vec3 normal = normalize(point - closest->center);  // points out of the surface
    Vec3 toLight = normalize({ -1.0, 1.5, 1.0 });

    // Surfaces facing the light are brighter.
    double diffuse = std::max(0.0, dot(normal, toLight));

    // If something blocks the way to the light, this point is in shadow.
    for (const Sphere& s : spheres) {
        if (hitSphere(s, point, toLight) > 0) {
            diffuse = 0;
            break;
        }
    }

    double ambient = 0.2;  // a little light everywhere, so shadows aren't black
    return closest->color * (ambient + 0.8 * diffuse);
}

// ---------- 5. Saving the picture as a BMP file ----------
// Write a number as 'count' bytes, smallest byte first (BMP requires this).
void writeNumber(std::ofstream& file, std::uint32_t value, int count) {
    for (int i = 0; i < count; i++) {
        file.put(static_cast<char>((value >> (8 * i)) & 255));
    }
}

bool saveBMP(const char* name, const std::vector<Vec3>& pixels, int width, int height) {
    std::ofstream file(name, std::ios::binary);
    if (!file) return false;

    int padding = (4 - (width * 3) % 4) % 4;  // each row must be a multiple of 4 bytes
    int dataSize = (width * 3 + padding) * height;

    // Header: describes the image.
    file << "BM";
    writeNumber(file, 54 + dataSize, 4);  // total file size
    writeNumber(file, 0, 4);
    writeNumber(file, 54, 4);             // where pixel data starts
    writeNumber(file, 40, 4);             // size of the info header
    writeNumber(file, width, 4);
    writeNumber(file, height, 4);
    writeNumber(file, 1, 2);
    writeNumber(file, 24, 2);             // 24 bits per pixel
    writeNumber(file, 0, 4);              // no compression
    writeNumber(file, dataSize, 4);
    writeNumber(file, 2835, 4);
    writeNumber(file, 2835, 4);
    writeNumber(file, 0, 4);
    writeNumber(file, 0, 4);

    // Pixels: BMP stores the bottom row first, in blue-green-red order.
    for (int y = height - 1; y >= 0; y--) {
        for (int x = 0; x < width; x++) {
            Vec3 c = pixels[y * width + x];
            for (double channel : {c.z, c.y, c.x}) {
                double clamped = std::min(1.0, std::max(0.0, channel));
                file.put(static_cast<char>(static_cast<int>(clamped * 255)));
            }
        }
        for (int i = 0; i < padding; i++) file.put(0);
    }
    return file.good();
}

// ---------- 6. Main: build the scene and shoot one ray per pixel ----------
int main() {
    const int width = 800;
    const int height = 450;

    std::vector<Sphere> spheres = {
        { { 0.0, 0.0, -4.0 }, 1.0,{ 0.9, 0.2, 0.2 } },         // red, middle
        { { -2.2, -0.3, -4.5 }, 0.7,{ 0.2, 0.8, 0.3 } },       // green, left
        { { 1.9, -0.5, -3.5 }, 0.5,{ 0.2, 0.4, 0.9 } },        // blue, right
        { { 0.0, -1001.0, -4.0 }, 1000.0,{ 0.8, 0.8, 0.5 } },  // floor (a giant sphere)
    };

    Vec3 camera = { 0.0, 0.3, 0.0 };
    std::vector<Vec3> pixels(width * height);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // Turn the pixel position into a direction from the camera.
            double u = (x + 0.5 - width / 2.0) / height;
            double v = (height / 2.0 - y - 0.5) / height;
            Vec3 dir = normalize({ u, v, -1.0 });

            pixels[y * width + x] = trace(camera, dir, spheres);
        }
    }

    if (!saveBMP("image.bmp", pixels, width, height)) {
        std::cerr << "Could not save image.bmp\n";
        return 1;
    }
    std::cout << "Done! Open image.bmp to see your picture.\n";
    return 0;
}