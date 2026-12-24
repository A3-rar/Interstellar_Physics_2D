#include <raylib.h>
#include <raymath.h>
#include <vector>

bool followsun = true;
bool trails = true;
bool networks = false;
bool pause = false;
bool vsync = true;
bool antialiasing = true;

int FPS = 144;
double accumulator = 0.0;
constexpr int screenwidth = 1920;
constexpr int screenheight = 1080;
constexpr double GC = 6.67430e-11; // m^3 / (kg * s^2)
constexpr double AU_METERS = 1.495978707e11; //Astronomical unit
constexpr double PIXELS_PER_AU = 7500;  // Adjust this value to change the simulation scale
constexpr double AU_PER_PIXEL = 1.0 / PIXELS_PER_AU; 
constexpr double METERS_PER_PIXEL = AU_METERS * AU_PER_PIXEL;
static unsigned int TIME_SCALE = 60*60*24*30; // N simulated seconds per real second, current month/second
static double FIXED_DT; // Simulated seconds advanced per physics update, sqrt of timescale

class Planet {
public:
static constexpr short trailsize = 10000; //length of the trail
int front = -1;
int rear = -1;
float radius;
double mass;
float distance = 0.0f;
float distanceSquared=0.0f;
double distanceMeters=0;
double accelerationMeters=0;
double accelerationPixels=0;
double deltaVelocityPixels=0;
const std::vector<Planet>& planets;
Vector2 trailqueue[trailsize];
Vector2 position;
Vector2 velocity;
Vector2 direction = {0,0};
Vector2 dirnorm = {0,0};
Vector2 offset;
Color color;

Planet(double mas,float rad,Vector2 pos,Vector2 vel,Color clr,const std::vector<Planet>& plts):radius(rad),mass(mas),position(pos),velocity(vel),planets(plts),color(clr){}

void enqueue(Vector2 pos) {
    if (front == -1) {
        front = 0;
        rear = 0;
    } else {
        rear = (rear + 1) % trailsize;
        if (rear == front) {
            front = (front + 1) % trailsize;
        }
    }
    trailqueue[rear] = pos;
}

int physics(double delta){
    for(const Planet& other: planets){
        if(&other != this){
            offset = Vector2Subtract(other.position, position);
            distanceSquared = Vector2LengthSqr(offset);
            if (distanceSquared < 0.001f) {continue;}
            distance = sqrtf(distanceSquared);
            direction = Vector2Scale(offset, 1.0f / distance);
            dirnorm = Vector2Normalize(direction);
            distanceMeters = distance * METERS_PER_PIXEL;
            deltaVelocityPixels = (GC*other.mass/(distanceMeters*distanceMeters)) / METERS_PER_PIXEL * delta;
            velocity = Vector2Add(velocity,Vector2Scale(dirnorm, static_cast<float>(deltaVelocityPixels)));
        }
    }
    return 0;
}
int updateposition(double delta){
    position =  Vector2Add(position,Vector2Scale(velocity, static_cast<float>(delta)));
    
    if( Vector2Distance(position,trailqueue[rear]) >= 100){  // change value to alter trail frequency, inversally proportional
        enqueue(position);
    }
    //bound();
    return 0;
}

int bound(){
    //horizontal
    if(position.x+radius >= screenwidth && velocity.x > 0 ){
        velocity.x *= -1;
    }
    if(position.x-radius <= 0 && velocity.x < 0 ){
        velocity.x *= -1;
    }
    //vertical
    if(position.y+radius >= screenheight && velocity.y > 0){
        velocity.y *= -1;
    }
    if(position.y-radius <= 0 && velocity.y < 0){
        velocity.y *= -1;
    }
    return 0;
}

int trail(){
    int i = front;
    int mod;
    while (i!=rear){
        mod=(i+1)%trailsize;
        DrawLineV(trailqueue[i],trailqueue[mod],color);
        i=mod;
    }
    
    return 0;
}

int network(){
    for(const Planet& other:planets){
        if(&other == this){continue;}
        DrawLineV(this->position,other.position,GRAY);
    }
    return 0;
}
int render(){
    if(trails){
        trail();
    }
    if(networks){
        network();
    }
    DrawCircleV(position,radius,color);
    return 0;
}
};

int actions(std::vector<Planet>& planets){
    if(IsKeyPressed(KEY_F)){
        followsun =!followsun;
    }
    if(IsKeyPressed(KEY_T)){
        trails = !trails;
    }
    if(IsKeyPressed(KEY_N)){
        networks = !networks;
    }
    if(IsKeyPressed(KEY_P)){
        pause = !pause;
    }
    if(IsKeyPressed(KEY_X)){
        for(auto& plt:planets){
            plt.front = -1;
            plt.rear = -1;
        }
    }
    if(TIME_SCALE <= 1866240000){
        if(TIME_SCALE >= 60 ){
            if(IsKeyPressed(KEY_UP)){
                TIME_SCALE *= 2;
            }
            if(IsKeyPressed(KEY_DOWN)){
                TIME_SCALE /= 2;
            }
        }
        else{
            TIME_SCALE = 60;
        }
    }
    else{
        TIME_SCALE = 1866240000;
    }
    return 0;
}

int cameractrl(Vector2& prevMousePos,Camera2D& camera,const std::vector<Planet>& planets){
    float wheel;
    Vector2 thisPos;
    Vector2 mousemov;
    wheel = GetMouseWheelMove();
        if (wheel != 0) {
            Vector2 mouseWorldPos = GetScreenToWorld2D(GetMousePosition(), camera);
            camera.offset = Vector2Multiply(GetMousePosition(),
            (Vector2){ static_cast<float>(GetRenderWidth()) / static_cast<float>(GetScreenWidth()),
                static_cast<float>(GetRenderHeight()) / static_cast<float>(GetScreenHeight()) });
                camera.target = mouseWorldPos;
                camera.zoom = Clamp(expf(logf(camera.zoom) + 0.2f * wheel), 0.0025f, 32.0f);
            }
        thisPos = GetMousePosition();
        mousemov = Vector2Subtract(prevMousePos, thisPos);
        prevMousePos = thisPos;

        if(followsun){
            camera.target = planets[0].position;
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            // Move camera target by the inverse of mouse delta
            camera.target = GetScreenToWorld2D(Vector2Add(camera.offset, mousemov), camera);
        }
        if(IsKeyPressed(KEY_R)){
            camera.target = {0,0};
            camera.offset = {screenwidth/2,screenheight/2};
        }
    return 0;
}

int loop(){
    float delta;
    Vector2 prevMousePos;
    Camera2D camera{};
    camera.zoom = 0.09f;
    camera.target = {0,0};
    camera.offset = {screenwidth/2,screenheight/2};
    prevMousePos = GetMousePosition();

    std::vector<Planet> planets = {
    // Sun (center)
    Planet(1.98847e30, 35, {0.0f, 0.0f}, {0.0f, AU_PER_PIXEL}, YELLOW, planets),
    // Mercury (0.387098 AU)
    Planet(3.3011e23, 4, {static_cast<float>(0.387098 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(47360.0 / METERS_PER_PIXEL)}, GRAY, planets),
    // Venus (0.723332 AU)
    Planet(4.8675e24, 7, {static_cast<float>(0.723332 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(35020.0 / METERS_PER_PIXEL)}, ORANGE, planets),
    // Earth (1.000000 AU)
    Planet(5.9722e24, 8, {static_cast<float>(PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(29780.0 / METERS_PER_PIXEL)}, GREEN, planets),
    // Moon (384,400 km from Earth, moving at 1.022 km/s relative to Earth)
    Planet(7.342e22, 2, {static_cast<float>(PIXELS_PER_AU + 384400000.0 / METERS_PER_PIXEL), 0.0f}, {0.0f, static_cast<float>((29780.0 + 1022.0) / METERS_PER_PIXEL)}, GRAY, planets),
    // Mars (1.523679 AU)
    Planet(6.4171e23, 5, {static_cast<float>(1.523679 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(24070.0 / METERS_PER_PIXEL)}, RED, planets),
    // Jupiter (5.2044 AU)
    Planet(1.8982e27, 22, {static_cast<float>(5.2044 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(13070.0 / METERS_PER_PIXEL)}, BEIGE, planets),
    // Saturn (9.5826 AU)
    Planet(5.6834e26, 18, {static_cast<float>(9.5826 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(9680.0 / METERS_PER_PIXEL)}, GOLD, planets),
    // Uranus (19.2184 AU)
    Planet(8.6810e25, 12, {static_cast<float>(19.2184 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(6800.0 / METERS_PER_PIXEL)}, SKYBLUE, planets),
    // Neptune (30.11 AU)
    Planet(1.0241e26, 11, {static_cast<float>(30.11 * PIXELS_PER_AU), 0.0f}, {0.0f, static_cast<float>(5430.0 / METERS_PER_PIXEL)}, BLUE, planets)
};

    //game loop
    while (!WindowShouldClose())
    {
        //logic
        delta = GetFrameTime();
        actions(planets);
        cameractrl(prevMousePos,camera,planets);
        FIXED_DT= sqrt(TIME_SCALE);
        
        //physics
        if(!pause){
            accumulator += delta * TIME_SCALE;
        }
        while (accumulator >= FIXED_DT){
            for (Planet& pt : planets){
                pt.physics(FIXED_DT);
            }
            for (Planet& pt : planets){
                pt.updateposition(FIXED_DT);
            }
            accumulator -= FIXED_DT;
        }
            
        //canvas
        BeginDrawing();
        ClearBackground(BLACK);
        
        //camera
        BeginMode2D(camera);            
        for (Planet& pt : planets){
            pt.render();
        }  
        EndMode2D();
        
        //hud
        DrawText("drag with LMB to pan camera\nscroll to zoom\npress T to toggle trails\npress N to toggle networks\npress R to reset camera\npress F to follow sun\npress P to pause\npress UP or DOWN to change \nspeed\npress X to reset trails\n", screenwidth-315, 15, 20, WHITE);
        DrawFPS(15,15);
        DrawText(TextFormat("Frame Time: %f", delta), 15, 35, 20, WHITE);
        DrawText(TextFormat("Speed(Months/sec): %d",TIME_SCALE/(60*60*24*30)), 15, 55, 20, WHITE);
        EndDrawing();
    }
    return 0;
}

int main(){
    // Initialize the window
    if(vsync){
        SetConfigFlags(FLAG_VSYNC_HINT);
    }
    if(antialiasing){
        SetConfigFlags(FLAG_MSAA_4X_HINT);
    }
    SetTargetFPS(FPS);
    
    InitWindow(GetMonitorWidth(0),GetMonitorHeight(0), "Space Physics System");
    loop();

    // Close the window and clean up
    CloseWindow();

    return 0;
}