#include <rasterizer/CPURender/Rasterizer.hpp>
#include <glm/glm.hpp>
#include <iostream>
#include <cstring>
#include <rasterizer/CPURender/RasterizerGeometry.hpp>
#include <rasterizer/CPURender/VertexProcessor.hpp>
#include <rasterizer/Constants.hpp>
#include <rasterizer/Model.hpp>

namespace rasterizer {
    Rasterizer::Rasterizer() {}

    void Rasterizer::initGeometryTest() {
        // Initialize the geometry
        numTriangles = 3;
        /*t1 = {{0.0, 0.0}, {0.0, 100.0}, {100.0, 0.0}};
        t2 = {{100.0, 200.0}, {100.0, 0.0}, {200.0, 50.0}};
        t3 = {{300.0, 200.0}, {350.0, 400.0}, {350.0, 250.0}};
        triangles.push_back(t1);
        triangles.push_back(t2);
        triangles.push_back(t3);*/
        line1 = {{200.0, 60.0}, {100 , 260}};
        lines.push_back(line1);
    }

    void Rasterizer::renderQueueInsert(ShadedTriangle tri, TriSource src) {
        triangles.push_back(tri);
        triSources.push_back(src);
        numTriangles++;
    }
    void Rasterizer::clearRenderQueue() {
        triangles.clear();
        lines.clear();
        lineABPoints.clear();
        triSources.clear();
        numLines = 0;
        numTriangles = 0;
    }
    void Rasterizer::destroy() {
        SDL_DestroySurface(surface);
        SDL_DestroyTexture(outputTexture);
    }
    void Rasterizer::update(GeometryReference* geometryBuffer, TriColorShadeMode shadeMode) {
        //std::cout << "uvTexture is " << (uvTexture == nullptr ? "NULL" : "set") << ", rendering " << numTriangles << " tris" << std::endl;
        lineABPoints.clear();
        SDL_RenderClear(sdlRenderer);
        Color colorRed = {255, 0, 0, 255};
        //Clear the renderer
        setSurfaceColor(surface, width, height, color);
        //Render Lines
        for (int i = 0; i < numLines; i++) {
            bresenhamLine(lineABPoints, lines[i].v0.x, lines[i].v0.y, lines[i].v1.x, lines[i].v1.y); 
        }
        // Lock surface once for all line and triangle rendering
        SDL_LockSurface(surface);
        uint32_t* pixelBuffer = (uint32_t*)surface->pixels;
        for (int i = 0; i < lineABPoints.size(); i++) {
            glm::ivec2 pos = lineABPoints[i];
            if (pos.x >= 0 && pos.x < width && pos.y >= 0 && pos.y < height) {
                pixelBuffer[pos.y * width + pos.x] = colorRed.bits;
            }
        }
        // Render all triangles directly to pixel buffer
        for (int i = 0; i < numTriangles; i++) {
            renderTriangle(pixelBuffer, depthBuffer.data(), geometryBuffer, shadeMode, i, width, height, triangles[i], uvTexture);
        }
        bool renderDepthBuffer = false;
        if (renderDepthBuffer) {
            for (int i = 0; i < width * height; i++) {
                uint8_t depth = round(255. * depthBuffer[i]);
                Color depthColor = {depth, depth, depth, 255};
                pixelBuffer[i] = depthColor.bits;
            }
        }
        SDL_UnlockSurface(surface);
        SDL_UpdateTexture(outputTexture, nullptr, surface->pixels, surface->pitch);
        SDL_RenderTexture(sdlRenderer, outputTexture, NULL, NULL);
        SDL_RenderPresent(sdlRenderer);
    } 
    void Rasterizer::update(TriColorShadeMode shadeMode) { // clear buffers
        GeometryReference empty{};
        empty.triangleIndex = -1;
        std::fill(geometryBuffer.begin(), geometryBuffer.end(), empty);
        std::fill(depthBuffer.begin(), depthBuffer.end(), 1.f); // Clear buffers
        update(geometryBuffer.data(), shadeMode);
    }


    bool Rasterizer::createCanvas(SDL_Renderer* renderer, SDL_Window* window, Color color, int width, int height) {
        this->width = width;
        this->height = height;
        this->color = color;
        sdlRenderer = renderer;
        if (renderer == nullptr) {
            std::cerr << "SDL_CreateRenderer Error: " << SDL_GetError() << std::endl;
            SDL_DestroyWindow(window);
            SDL_Quit();
            return false;
        }

        depthBuffer.resize(width * height);
        geometryBuffer.resize(width * height);

        // Fill the window with a solid color
        surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
        setSurfaceColor(surface, width, height, color);
        // Create a texture that can be sent to the gpu from the (cpu-owned) surface 
        outputTexture = SDL_CreateTexture(sdlRenderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, width, height );
        return true;
    }

    void Rasterizer::setSurfaceColor(SDL_Surface *surface, int width, int height, Color color) {
        SDL_LockSurface(surface);
        // Use memset for fast clearing if color is black (0x00000000)
        // For other colors, use fast fill
        uint32_t fill_color = color.bits;
        uint32_t* pixels = (uint32_t*)surface->pixels;
        int pixel_count = width * height;
        // memset only works for 0, but we can use it for black background
        if (fill_color == 0) {
            memset(pixels, 0, pixel_count * sizeof(uint32_t));
        } else {
            // Fast fill for any color
            for (int i = 0; i < pixel_count; i++) {
                pixels[i] = fill_color;
            }
        }
        SDL_UnlockSurface(surface);
    }


    void bresenhamLineH(std::vector<glm::ivec2>& points, int x0, int y0, int x1, int y1) {
        if (x0 > x1) { // Swap points 1 and 2
            int tmp = x0;
            x0 = x1;
            x1 = tmp;
            tmp = y0;
            y0 = y1;
            y1 = tmp;
        }
        int dx = x1 - x0;
        int dy = y1 - y0;

        int dir = (dy < 0) ? -1 : 1;
        dy *= dir;
        
        if (dx != 0) {
            int y = y0;
            int p = 2 * dy - dx;
            for (int i = 0; i <= dx; i++) {
                points.push_back({x0 + i, y});
                if (p >= 0) {
                    y += dir;
                    p = p - 2*dx;
                }
                p = p + 2*dy;
            }
        }
    }

    float wedge2(glm::vec2 a, glm::vec2 b) {
        return a.x * b.y - a.y * b.x;
    }

    void bresenhamLineV(std::vector<glm::ivec2>& points, int x0, int y0, int x1, int y1) {
        if (y0 > y1) { // Swap points 1 and 2
            int tmp = x0;
            x0 = x1;
            x1 = tmp;
            tmp = y0;
            y0 = y1;
            y1 = tmp;
        }
        int dx = x1 - x0;
        int dy = y1 - y0;

        int dir = (dx < 0) ? -1 : 1;
        dx *= dir;
        
        if (dy != 0) {
            int x = x0;
            int p = 2 * dx - dy;
            for (int i = 0; i <= dy; i++) {
                points.push_back({x, y0 + i});
                if (p >= 0) {
                    x += dir;
                    p = p - 2*dy;
                }
                p = p + 2*dx;
            }
        }
    }

    // Used this video to learn Bresenham's line algorithm https://youtu.be/CceepU1vIKo?si=9oqYiaLDjKdF_4-t
    void bresenhamLine(std::vector<glm::ivec2>& points, int x0, int y0, int x1, int y1) {
        if (abs(x1 - x0) > abs(y1-y0)) {
            return bresenhamLineH(points, x0, y0, x1, y1);
        } else {
            return bresenhamLineV(points, x0, y0, x1, y1);
        }
    }

    void updateLREdgesH(std::vector<int>& LPoints, std::vector<int>& RPoints, int minY, int x0, int y0, int x1, int y1) {
        if (x0 > x1) { // Swap points 1 and 2
            int tmp = x0;
            x0 = x1;
            x1 = tmp;
            tmp = y0;
            y0 = y1;
            y1 = tmp;
        }
        int dx = x1 - x0;
        int dy = y1 - y0;

        int dir = (dy < 0) ? -1 : 1;
        dy *= dir;
        
        if (dx != 0) {
            int y = y0;
            int p = 2 * dy - dx;
            for (int i = 0; i <= dx; i++) {
                int yIdx = y - minY;
                if (x0 + i < LPoints[yIdx]) {
                    LPoints[yIdx] = x0 + i;
                }            
                if (x0 + i > RPoints[yIdx]) {
                    RPoints[yIdx] = x0 + i;
                }
                if (p >= 0) {
                    y += dir;
                    p = p - 2*dx;
                }
                p = p + 2*dy;
            }
        }
    }
    void updateLREdgesV(std::vector<int>& LPoints, std::vector<int>& RPoints, int minY, int x0, int y0, int x1, int y1) {

        if (y0 > y1) { // Swap points 1 and 2
            int tmp = x0;
            x0 = x1;
            x1 = tmp;
            tmp = y0;
            y0 = y1;
            y1 = tmp;
        }
        int dx = x1 - x0;
        int dy = y1 - y0;

        int dir = (dx < 0) ? -1 : 1;
        dx *= dir;
        
        if (dy != 0) {
            int x = x0;
            int p = 2 * dx - dy;
            for (int i = 0; i <= dy; i++) {
                int yIdx = y0 + i - minY;
                if (x < LPoints[yIdx]) {
                    LPoints[yIdx] = x;
                }            
                if (x > RPoints[yIdx]) {
                    RPoints[yIdx] = x;
                }
                if (p >= 0) {
                    x += dir;
                    p = p - 2 * dy;
                }
                p = p + 2 * dx;
            }
        }
    }

    // Uses bresenham's line algorithm to generate an array of the leftmost and rightmost points in the triangle for each row
    void getTriangleMaxMinArrays(std::vector<int>& LPointsArray,std::vector<int>& RPointsArray, int minY, int x0, int y0, int x1, int y1) {
        if (abs(x1 - x0) > abs(y1-y0)) {
            return updateLREdgesH(LPointsArray, RPointsArray, minY, x0, y0, x1, y1);
        } else {
            return updateLREdgesV(LPointsArray, RPointsArray, minY, x0, y0, x1, y1);
        }
    }

    // A is left-part of base, B is right-part of base, C is the third point
    // The UV mappings for these triangle vertices onto texture are provided as uvA-C.
    void renderTriangle(uint32_t* pixelBuffer, float* depthBuffer, GeometryReference* geometryBuffer, TriColorShadeMode shadeMode, int triangleIndex, int width, int height, ShadedTriangle& tri, Texture* texture) {
        int maxY = std::max(std::max(tri.v0.y, tri.v1.y), tri.v2.y);
        int minY = std::min(std::min(tri.v0.y, tri.v1.y), tri.v2.y);
        if (maxY < minY) {
            std::cout << "Rendering issue: minY greater than maxY" << std::endl;
            return;
        }
        int triHeight = maxY - minY + 1;
        std::vector<int> leftPoints(triHeight, 1000000);
        std::vector<int> rightPoints(triHeight, -1000000);
        getTriangleMaxMinArrays(leftPoints, rightPoints, minY, tri.v0.x, tri.v0.y, tri.v1.x, tri.v1.y);
        getTriangleMaxMinArrays(leftPoints, rightPoints, minY, tri.v1.x, tri.v1.y, tri.v2.x, tri.v2.y);
        getTriangleMaxMinArrays(leftPoints, rightPoints, minY, tri.v2.x, tri.v2.y, tri.v0.x, tri.v0.y);
        // Pre-calculate triangle area once
        float _2A_abc = wedge2((tri.v0 - tri.v1), (tri.v2 - tri.v1));
        if (std::abs(_2A_abc) < epsilon_8) {
            return; // Degenerate triangle
        }
        _2A_abc = std::abs(_2A_abc);

        for (int y = 0; y < triHeight; y++) {
            int lx = leftPoints[y];
            int rx = rightPoints[y];
            int screenY = y + minY;
            
            // Bounds check
            if (screenY < 0 || screenY >= height) continue;
            
            // Draw a line from lx to rx
            for (int x = lx; x <= rx; x++) {
                // Bounds check
                if (x < 0 || x >= width) continue;
        
                // calculate depth
                glm::vec2 X = {x, screenY};
                float _2A_xbc = std::abs(wedge2((X - tri.v1), (X - tri.v2)));
                float _2A_xca = std::abs(wedge2((X - tri.v2), (X - tri.v0)));
                float alpha = _2A_xbc / _2A_abc;
                float beta  = _2A_xca / _2A_abc;
                float gamma = 1.0 - alpha - beta;
                float depth = alpha * tri.zNDC0 + beta * tri.zNDC1 + gamma * tri.zNDC2;

                int pixelIndex = screenY * width + x;
                if (depth >= depthBuffer[pixelIndex]){
                    continue;    
                }

                VertexData interpolatedPayload;
                float invW = alpha * tri.perspectiveCorrection0 + beta * tri.perspectiveCorrection1 + gamma * tri.perspectiveCorrection2;
                for (int i = 0; i < VertexData::MAX_SIZE; i++) {
                    interpolatedPayload.data[i] = (alpha * tri.a0.data[i] * tri.perspectiveCorrection0 + beta  * tri.a1.data[i] * tri.perspectiveCorrection1
                        + gamma * tri.a2.data[i] * tri.perspectiveCorrection2) / invW;
                }

                glm::vec3 normal = glm::normalize(VertexProcessor::getNormal(interpolatedPayload));
                //very simple shading
                glm::vec3 lightDirection = {1.f, 1.f, 1.f};
                lightDirection = glm::normalize(lightDirection);
                float intensity  = glm::max(0.4f, glm::dot(normal, glm::normalize(lightDirection)));
                Color color;
                switch (shadeMode) {
                    case NONE: {
                        // Don't shade the triangle (example case: rendering depth buffer)
                        break;
                    }
                    case TEXTURE: {
                        if (texture == nullptr) { 
                           std::cerr << "Warning: Texture not provided, but texture coloring mode selected\n";
                        }
                        // Interpolate UV
                        glm::vec2 uv = VertexProcessor::getUV(interpolatedPayload);
                        Color texColor = sampleTexture(texture, uv);
                        color = { (uint8_t)(texColor.channels.r * intensity), (uint8_t)(texColor.channels.g * intensity), (uint8_t)(texColor.channels.b * intensity), 255 };
                        break;
                    }
                    case RGB: {
                        if (texture != nullptr) { 
                           std::cerr << "Warning: Texture provided, but RGB coloring mode selected\n";
                        }
                        color = {(uint8_t)(intensity * alpha * 255), (uint8_t)(intensity * beta * 255), (uint8_t)(intensity * gamma * 255), 255};
                        break;
                    }
                    case Vertex: {
                        // {tri.a0.data[tri.a0.EXTRA], tri.a0.data[tri.a0.EXTRA + 1], tri.a0.data[tri.a0.EXTRA + 2]} stores the color of the vertex
                        float r = interpolatedPayload.data[VertexData::EXTRA] * intensity;
                        float g = interpolatedPayload.data[VertexData::EXTRA + 1] * intensity;
                        float b = interpolatedPayload.data[VertexData::EXTRA + 2] * intensity;
                        color = { (uint8_t)r, (uint8_t)g, (uint8_t)b, 255 };
                        break;
                    }
                }

                depthBuffer[pixelIndex] = depth;
                geometryBuffer[pixelIndex] = {triangleIndex, alpha, beta, gamma, interpolatedPayload};
                // Write directly to pixel buffer (no vector, no lock/unlock)
                pixelBuffer[screenY * width + x] = color.bits;
            }
        } 
    }
    void Rasterizer::setTexture(Texture* tex) { uvTexture = tex; }
}