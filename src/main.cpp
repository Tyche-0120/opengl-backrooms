#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include "Files.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// All measurements are in metres. No images, models, fonts or audio are loaded.
constexpr int N=9, CELL_COUNT=N*N;
constexpr float S=4.8f, HEIGHT=3.15f, EYE=1.62f, RADIUS=0.28f;
constexpr int DX[4]={0,1,0,-1}, DZ[4]={-1,0,1,0};
unsigned randomSeed() {
    // Mix the clock as well: older MinGW versions can have deterministic random_device.
    auto ticks=std::chrono::high_resolution_clock::now().time_since_epoch().count();
    std::uint64_t value=std::uint64_t(ticks)^std::uint64_t(std::random_device{}());
    value=(value^(value>>30))*UINT64_C(0xbf58476d1ce4e5b9);
    value=(value^(value>>27))*UINT64_C(0x94d049bb133111eb);
    return unsigned(value^(value>>31));
}
using V2=glm::vec2;
using V3=glm::vec3;
using V4=glm::vec4;
struct Cell { int walls=15; };
struct Segment { V2 a,b; };
float ground(float z) { return glm::clamp((z-3*S)/S,0.0f,1.0f)*0.95f; }
float segmentDistance(V2 p,const Segment& s) {
    V2 d=s.b-s.a;
    return glm::length(p-(s.a+glm::clamp(glm::dot(p-s.a,d)/glm::dot(d,d),0.0f,1.0f)*d));
}

struct World {
    std::array<Cell,CELL_COUNT> cells;
    std::vector<Segment> walls;
    unsigned seed;
    int passages=0, branches=0;
    explicit World(unsigned value):seed(value) {
        std::mt19937 rng(seed);
        std::array<bool,CELL_COUNT> seen{};
        std::vector<int> stack{0}; seen[0]=true;
        // Randomized DFS spanning tree guarantees that every cell is reachable.
        while(!stack.empty()) {
            int a=stack.back(),x=a%N,z=a/N;
            std::vector<int> options;
            for(int d=0;d<4;d++) {
                int nx=x+DX[d],nz=z+DZ[d];
                if(nx>=0&&nz>=0&&nx<N&&nz<N&&!seen[nz*N+nx]) options.push_back(d);
            }
            if(options.empty()) {stack.pop_back();continue;}
            int d=options[rng()%options.size()],b=(z+DZ[d])*N+x+DX[d];
            open(a,b,d); seen[b]=true;stack.push_back(b);
        }
        // Open a few additional edges: loops and multiple choices, no isolated rooms.
        for(int i=0;i<12;i++) {
            int x=1+int(rng()%(N-2)),z=1+int(rng()%(N-2)),d=1+int(rng()%2);
            open(z*N+x,(z+DZ[d])*N+x+DX[d],d);
        }
        // A three-way junction is guaranteed regardless of the random seed.
        int mid=(N/2)*N+N/2;
        for(int d=0;d<3;d++) open(mid,mid+DZ[d]*N+DX[d],d);
        for(int z=0;z<N;z++) for(int x=0;x<N;x++) {
            int a=z*N+x,degree=0;
            for(int d=0;d<4;d++) degree+=!(cells[a].walls&(1<<d));
            branches+=degree>=3;
            if(!(cells[a].walls&2)) passages++;
            if(!(cells[a].walls&4)) passages++;
            float x0=x*S,z0=z*S;
            if(cells[a].walls&1) walls.push_back({{x0,z0},{x0+S,z0}});
            if(cells[a].walls&8) walls.push_back({{x0,z0},{x0,z0+S}});
            if(x==N-1) walls.push_back({{x0+S,z0},{x0+S,z0+S}});
            if(z==N-1) walls.push_back({{x0,z0+S},{x0+S,z0+S}});
        }
    }
    void open(int a,int b,int d) {cells[a].walls&=~(1<<d);cells[b].walls&=~(1<<((d+2)%4));}
    bool walkable(V2 p) const {
        if(p.x<RADIUS||p.y<RADIUS||p.x>N*S-RADIUS||p.y>N*S-RADIUS) return false;
        for(const auto& w:walls) if(segmentDistance(p,w)<RADIUS+0.08f) return false;
        return true;
    }
    V2 move(V2 p,V2 delta) const {
        // Substeps prevent tunnelling; separate axes permit sliding along walls.
        int steps=std::max(1,int(std::ceil(glm::length(delta)/0.07f)));
        delta/=float(steps);
        for(int i=0;i<steps;i++) {
            V2 q=p+V2(delta.x,0); if(walkable(q)) p=q;
            q=p+V2(0,delta.y); if(walkable(q)) p=q;
        }
        return p;
    }
    int reachable() const {
        std::array<bool,CELL_COUNT> seen{}; std::queue<int> q; q.push(0);seen[0]=true;
        int count=0;
        while(!q.empty()) {
            int a=q.front();q.pop();count++;
            for(int d=0;d<4;d++) if(!(cells[a].walls&(1<<d))) {
                int b=a+DZ[d]*N+DX[d];
                if(b<0||b>=CELL_COUNT) throw std::runtime_error("Open outer boundary");
                if(!seen[b]) {seen[b]=true;q.push(b);}
            }
        }
        return count;
    }
};

struct Vertex {V3 p,n;V2 uv;float material;};
struct Mesh {
    std::vector<Vertex> vertices; GLuint vao=0,vbo=0;
    void quad(V3 a,V3 b,V3 c,V3 d,float material,V2 scale=V2(1)) {
        V3 n=glm::normalize(glm::cross(b-a,c-a));
        Vertex v[4]={{a,n,{0,0},material},{b,n,{scale.x,0},material},
                     {c,n,scale,material},{d,n,{0,scale.y},material}};
        for(int i:{0,1,2,0,2,3}) vertices.push_back(v[i]);
    }
    void upload() {
        glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
        const int sizes[4]={3,3,2,1};const size_t offsets[4]={offsetof(Vertex,p),offsetof(Vertex,n),offsetof(Vertex,uv),offsetof(Vertex,material)};
        for(int i=0;i<4;i++) {glEnableVertexAttribArray(i);glVertexAttribPointer(i,sizes[i],GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[i]));}
    }
    void draw() {glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,0,GLsizei(vertices.size()));}
    void destroy() {glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);}
};

// A tiny authored 5x7 pixel alphabet, rendered as rectangles, not a font file.
std::array<unsigned char,7> glyph(char c) {
    switch(c) {
    case 'A':return {14,17,17,31,17,17,17};case 'B':return {30,17,17,30,17,17,30};
    case 'C':return {14,17,16,16,16,17,14};case 'D':return {30,17,17,17,17,17,30};
    case 'E':return {31,16,16,30,16,16,31};case 'F':return {31,16,16,30,16,16,16};
    case 'G':return {14,17,16,23,17,17,15};case 'H':return {17,17,17,31,17,17,17};
    case 'I':return {31,4,4,4,4,4,31};case 'J':return {7,2,2,2,18,18,12};
    case 'K':return {17,18,20,24,20,18,17};case 'L':return {16,16,16,16,16,16,31};
    case 'M':return {17,27,21,21,17,17,17};case 'N':return {17,25,21,19,17,17,17};
    case 'O':return {14,17,17,17,17,17,14};case 'P':return {30,17,17,30,16,16,16};
    case 'Q':return {14,17,17,17,21,18,13};case 'R':return {30,17,17,30,20,18,17};
    case 'S':return {15,16,16,14,1,1,30};case 'T':return {31,4,4,4,4,4,4};
    case 'U':return {17,17,17,17,17,17,14};case 'V':return {17,17,17,17,17,10,4};
    case 'W':return {17,17,17,21,21,21,10};case 'X':return {17,17,10,4,10,17,17};
    case 'Y':return {17,17,10,4,4,4,4};case 'Z':return {31,1,2,4,8,16,31};
    case '0':return {14,17,19,21,25,17,14};case '1':return {4,12,4,4,4,4,14};
    case '2':return {14,17,1,2,4,8,31};case '3':return {30,1,1,14,1,1,30};
    case '4':return {2,6,10,18,31,2,2};case '5':return {31,16,16,30,1,1,30};
    case '6':return {14,16,16,30,17,17,14};case '7':return {31,1,2,4,8,8,8};
    case '8':return {14,17,17,14,17,17,14};case '9':return {14,17,17,15,1,1,14};
    case '.':return {0,0,0,0,0,6,6};case ':':return {0,6,6,0,6,6,0};
    case '-':return {0,0,0,31,0,0,0};case '/':return {1,2,2,4,8,8,16};
    case '>':return {16,8,4,2,4,8,16};case '+':return {0,4,4,31,4,4,0};
    default:return {0,0,0,0,0,0,0};
    }
}
void wallText(Mesh& m,V3 start,V3 right,const std::string& text,float pixel) {
    for(char c:text) {
        auto rows=glyph(c);
        for(int y=0;y<7;y++)for(int x=0;x<5;x++) if(rows[y]&(1<<(4-x))) {
            V3 a=start+right*(x*pixel)-V3(0,y*pixel,0);
            m.quad(a,a-V3(0,pixel,0),a+right*pixel-V3(0,pixel,0),a+right*pixel,7);
        }
        start+=right*pixel*6.0f;
    }
}
struct Light {V3 position,color;};
void buildScene(const World& world,Mesh& m,std::vector<Light>& lights) {
    for(int z=0;z<N;z++)for(int x=0;x<N;x++) {
        float a=x*S,b=(x+1)*S,c=z*S,d=(z+1)*S,h0=ground(c),h1=ground(d);
        m.quad({a,h0,c},{a,h1,d},{b,h1,d},{b,h0,c},0,{S,S});
        m.quad({a,h0+HEIGHT,c},{b,h0+HEIGHT,c},{b,h1+HEIGHT,d},{a,h1+HEIGHT,d},2,{S,S});
        float cx=(a+b)*0.5f,cz=(c+d)*0.5f,cy=ground(cz)+HEIGHT;
        // Three-dimensional narrow fixture rim; panel emission corresponds to a point light.
        m.quad({cx-.95f,cy-.055f,cz-.23f},{cx+.95f,cy-.055f,cz-.23f},{cx+.95f,cy-.055f,cz+.23f},{cx-.95f,cy-.055f,cz+.23f},5);
        m.quad({cx-.88f,cy-.065f,cz-.16f},{cx+.88f,cy-.065f,cz-.16f},{cx+.88f,cy-.065f,cz+.16f},{cx-.88f,cy-.065f,cz+.16f},4,{1.76f,.32f});
        // Some lights remain very dim, creating a calm dark zone, without hard flashes.
        bool dim=(x*13+z*7)%11==3||(x>=2&&x<=4&&z>=6);float strength=dim?.12f:1.0f;
        V3 tint=x>=6?V3(.63f,.85f,1.0f):V3(1.0f,.88f,.59f);
        lights.push_back({{cx,cy-.20f,cz},tint*strength});
    }
    int wi=0;
    for(const auto& w:world.walls) {
        V2 direction=glm::normalize(w.b-w.a),side(-direction.y,direction.x);
        for(int face:{-1,1}) {
            V2 off=side*(0.075f*float(face));
            V2 a=w.a+off,b=w.b+off;
            V3 p(a.x,ground(a.y),a.y),q(b.x,ground(b.y),b.y);
            if(face==1) m.quad(p,q,q+V3(0,HEIGHT,0),p+V3(0,HEIGHT,0),1,{S,HEIGHT});
            else m.quad(q,p,p+V3(0,HEIGHT,0),q+V3(0,HEIGHT,0),1,{S,HEIGHT});
            // Skirting boards are procedural geometry, inside the collision margin.
            V3 lift(side.x*float(face)*.012f,0,side.y*float(face)*.012f);
            m.quad(p+lift,q+lift,q+lift+V3(0,.14f,0),p+lift+V3(0,.14f,0),3,{S,.14f});
            if(wi%9==2) {
                V3 origin=(p+q)*.5f+V3(0,0.03f,0)+lift*2.0f;
                V3 along(direction.x*float(face),0,direction.y*float(face));
                // A locked service door is a surface on an existing solid wall.
                V3 left=origin-along*.48f;
                m.quad(left,left+along*.96f,left+along*.96f+V3(0,2.18f,0),left+V3(0,2.18f,0),6,{.96f,2.18f});
                V3 label=origin-along*.35f+V3(0,1.88f,0)+lift;
                wallText(m,label,along,"B-07",.022f);
                V3 knob=origin+along*.33f+V3(0,1.02f,0)+lift;
                m.quad(knob,knob+along*.06f,knob+along*.06f+V3(0,.06f,0),knob+V3(0,.06f,0),5);
            } else if(wi%7==0) {
                V3 along(direction.x*float(face),0,direction.y*float(face));
                V3 p0=(p+q)*.5f-along*.78f+V3(0,2.03f,0)+lift*3.0f;
                wallText(m,p0,along,wi%14==0?"LEVEL 00":"SECTOR >",.031f);
            }
        }
        wi++;
    }
}

std::string readFile(const files::Path& path) {
    return files::read(path);
}
GLuint loadProgram(const files::Path& folder,const std::string& name) {
    GLuint program=glCreateProgram(); std::vector<GLuint> compiled;
    try {
        for(int i=0;i<2;i++) {
            std::string source=readFile(folder/(name+(i==0?".vert":".frag")));
            const char* code=source.c_str();GLuint shader=glCreateShader(i==0?GL_VERTEX_SHADER:GL_FRAGMENT_SHADER);
            compiled.push_back(shader);glShaderSource(shader,1,&code,nullptr);glCompileShader(shader);
            GLint ok;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok) {char log[4096];glGetShaderInfoLog(shader,4096,nullptr,log);throw std::runtime_error(name+": "+log);}
            glAttachShader(program,shader);
        }
        glLinkProgram(program);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) {char log[4096];glGetProgramInfoLog(program,4096,nullptr,log);throw std::runtime_error(log);}
        for(auto shader:compiled) glDeleteShader(shader);
        return program;
    } catch(...) {for(auto shader:compiled) glDeleteShader(shader);glDeleteProgram(program);throw;}
}

struct UIvertex {V2 position;V4 color;};
struct Overlay {
    std::vector<UIvertex> v;GLuint vao=0,vbo=0;
    void triangle(V2 a,V2 b,V2 c,V4 color) {v.push_back({a,color});v.push_back({b,color});v.push_back({c,color});}
    void rect(float x,float y,float w,float h,V4 c) {triangle({x,y},{x+w,y},{x+w,y+h},c);triangle({x,y},{x+w,y+h},{x,y+h},c);}
    void line(V2 a,V2 b,float width,V4 color) {
        if(glm::length(b-a)<.001f) return;
        V2 d=glm::normalize(b-a),p(-d.y,d.x);p*=width/2;
        triangle(a+p,b+p,b-p,color);triangle(a+p,b-p,a-p,color);
    }
    void text(float x,float y,const std::string& s,float scale,V4 color) {
        for(char c:s) {auto rows=glyph(c);for(int j=0;j<7;j++)for(int i=0;i<5;i++)if(rows[j]&(1<<(4-i)))rect(x+i*scale,y+j*scale,scale,scale,color);x+=6*scale;}
    }
    void init() {glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(UIvertex),nullptr);
        glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(UIvertex),reinterpret_cast<void*>(sizeof(V2)));}
    void draw(GLuint program,int w,int h) {
        glUseProgram(program);glUniform2f(glGetUniformLocation(program,"resolution"),float(w),float(h));
        glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(UIvertex),v.data(),GL_STREAM_DRAW);
        glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES,0,GLsizei(v.size()));glDisable(GL_BLEND);glEnable(GL_DEPTH_TEST);v.clear();
    }
    void destroy(){glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);}
};

struct Camera {
    V3 position{S*.5f,EYE,S*.5f};float yaw=-90,pitch=0,fov=68;
    bool captured=true,first=true;double lastX=0,lastY=0;
    V3 front() const {float y=glm::radians(yaw),p=glm::radians(pitch);return {cos(y)*cos(p),sin(p),sin(y)*cos(p)};}
};
void mouseCallback(GLFWwindow* win,double x,double y) {
    auto* cam=static_cast<Camera*>(glfwGetWindowUserPointer(win));
    if(!cam->captured) return;
    if(cam->first) {cam->lastX=x;cam->lastY=y;cam->first=false;}
    cam->yaw+=float(x-cam->lastX)*.085f;cam->pitch=glm::clamp(cam->pitch+float(cam->lastY-y)*.085f,-82.0f,82.0f);
    cam->lastX=x;cam->lastY=y;
}
void scrollCallback(GLFWwindow* win,double,double y) {
    auto* cam=static_cast<Camera*>(glfwGetWindowUserPointer(win));cam->fov=glm::clamp(cam->fov-float(y)*2.0f,45.0f,85.0f);
}
void saveScreenshot(const files::Path& path,int w,int h) {
    std::vector<unsigned char> pixels(size_t(w)*h*3);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadBuffer(GL_BACK);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    files::create_directories(path.parent_path());
    std::ostringstream out(std::ios::binary);
    out<<"P6\n"<<w<<' '<<h<<"\n255\n";
    for(int y=h-1;y>=0;y--) out.write(reinterpret_cast<char*>(pixels.data()+size_t(y)*w*3),w*3);
    files::write(path,out.str());
    std::cout<<"Screenshot: "<<path.string()<<'\n';
}
void hud(Overlay& ui,const World& world,const Camera& cam,int w,int h,float fps,bool help,int discovered) {
    float scale=std::max(1.0f,float(w)/1280.0f),margin=26*scale;
    V4 ivory(.87f,.86f,.71f,1),muted(.64f,.67f,.57f,1),amber(.91f,.70f,.32f,1);
    ui.rect(margin,margin,278*scale,77*scale,{.025f,.035f,.03f,.86f});
    ui.rect(margin,margin,3*scale,77*scale,amber);
    ui.text(margin+16*scale,margin+13*scale,"THE QUIET LEVEL",2*scale,ivory);
    ui.text(margin+16*scale,margin+39*scale,"00 / LIMINAL MAINTENANCE",scale,muted);
    ui.text(margin+16*scale,margin+56*scale,"SEED "+std::to_string(world.seed),scale,muted);
    float size=224*scale,x=float(w)-size-margin,y=margin,mapScale=(size-24*scale)/(N*S);
    ui.rect(x,y,size,size+39*scale,{.025f,.035f,.03f,.94f});
    ui.text(x+12*scale,y+12*scale,"SURVEY / LEVEL 00",scale,ivory);
    V2 origin(x+12*scale,y+31*scale);
    ui.rect(origin.x,origin.y,size-24*scale,size-24*scale,{.16f,.18f,.15f,1});
    ui.rect(origin.x,origin.y+3*S*mapScale,size-24*scale,S*mapScale,{.33f,.28f,.15f,1});
    for(const auto& wall:world.walls)ui.line(origin+wall.a*mapScale,origin+wall.b*mapScale,1.6f*scale,{.67f,.68f,.52f,1});
    V2 pos=origin+V2(cam.position.x,cam.position.z)*mapScale;
    float angle=glm::radians(cam.yaw);V2 f(cos(angle),sin(angle)),r(-f.y,f.x);
    ui.triangle(pos+f*6.5f*scale,pos-f*4.0f*scale+r*3.8f*scale,pos-f*4.0f*scale-r*3.8f*scale,amber);
    ui.text(x+12*scale,y+size+18*scale,"N UP   AMBER = RAMP",scale,muted);
    std::ostringstream status;status<<std::fixed<<std::setprecision(1)<<"X "<<cam.position.x<<"  Y "<<cam.position.y<<"  Z "<<cam.position.z;
    ui.rect(margin,float(h)-74*scale,425*scale,49*scale,{.025f,.035f,.03f,.82f});
    ui.text(margin+12*scale,float(h)-62*scale,status.str(),scale,ivory);
    std::ostringstream info;info<<int(fps)<<" FPS / SURVEY "<<discovered<<" OF "<<CELL_COUNT<<" / F1 HELP";
    ui.text(margin+12*scale,float(h)-43*scale,info.str(),scale,muted);
    ui.rect(w*.5f-2*scale,h*.5f-2*scale,4*scale,4*scale,{.82f,.81f,.65f,.45f});
    if(help) {
        float y0=float(h)-181*scale;
        ui.rect(margin,y0,425*scale,95*scale,{.025f,.035f,.03f,.9f});
        ui.text(margin+12*scale,y0+12*scale,"WASD MOVE / MOUSE LOOK / SHIFT WALK FASTER",scale,ivory);
        ui.text(margin+12*scale,y0+32*scale,"SCROLL FOV / TAB RELEASE OR CAPTURE MOUSE",scale,muted);
        ui.text(margin+12*scale,y0+52*scale,"F12 SCREENSHOT / R NEW SEED / ESC QUIT",scale,muted);
        ui.text(margin+12*scale,y0+72*scale,"NO RUSH. THE LIGHTS WILL STAY ON.",scale,amber);
    }
}

void selfTest() {
    int totalPassages=0;
    for(unsigned seed=0;seed<1000;seed++) {
        World a(seed),b(seed);
        if(a.reachable()!=CELL_COUNT||a.branches<1||a.passages<6) throw std::runtime_error("Connectivity invariant failed");
        for(int i=0;i<CELL_COUNT;i++) {
            if(a.cells[i].walls!=b.cells[i].walls) throw std::runtime_error("Seed reproducibility failed");
            int x=i%N,z=i/N;
            V2 center((x+.5f)*S,(z+.5f)*S);
            if(!a.walkable(center))throw std::runtime_error("Cell centre blocked");
            for(int d=0;d<4;d++) {
                V2 end=center+V2(float(DX[d]),float(DZ[d]))*S;
                V2 moved=a.move(center,end-center);
                if(a.cells[i].walls&(1<<d)) {
                    if(glm::distance(moved,end)<.1f)throw std::runtime_error("Wall tunnelling detected");
                } else if(glm::distance(moved,end)>.01f)throw std::runtime_error("Passage blocked");
            }
        }
        for(const auto& wall:a.walls) {
            V2 mid=(wall.a+wall.b)*.5f;
            if(a.walkable(mid)) throw std::runtime_error("Wall collision missing");
        }
        // Diagonal and corner motion must end outside every wall capsule.
        std::mt19937 rng(seed);
        V2 p(S*.5f);
        for(int j=0;j<100;j++) {
            V2 delta((int(rng()%201)-100)*.024f,(int(rng()%201)-100)*.024f);
            p=a.move(p,delta);
            if(!a.walkable(p))throw std::runtime_error("Invalid diagonal collision result");
        }
        totalPassages+=a.passages;
    }
    if(ground(0)!=0||std::abs(ground(N*S)-.95f)>.001f)throw std::runtime_error("Ramp endpoint failed");
    for(int i=0;i<1000;i++) {
        float z=float(i)*N*S/1000;
        if(std::abs(ground(z+.001f)-ground(z))>.001f)throw std::runtime_error("Discontinuous floor");
    }
    std::cout<<"PASS: 1000 seeds; connected 81-cell layouts, "<<totalPassages
             <<" passages checked; branches, deterministic generation, wall/diagonal collision, continuous ramp.\n";
}

int main(int argc,char** argv) {
    try {
        unsigned seed=randomSeed();bool gallery=false,smoke=false;
        files::Path capture="docs/screenshots";
        for(int i=1;i<argc;i++) {
            std::string arg=argv[i];
            if(arg=="--self-test") {selfTest();return 0;}
            if(arg=="--seed"&&i+1<argc)seed=unsigned(std::stoul(argv[++i]));
            else if(arg=="--gallery")gallery=true;
            else if(arg=="--smoke-test")smoke=true;
            else if(arg=="--capture-dir"&&i+1<argc)capture=files::Path(argv[++i]);
        }
        auto shaderDir=files::executable(argv[0]).parent_path()/"shaders";
        if(!files::exists(shaderDir)) shaderDir="shaders";
        glfwSetErrorCallback([](int error,const char* message){std::cerr<<"GLFW "<<error<<": "<<message<<'\n';});
        if(!glfwInit())throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);glfwWindowHint(GLFW_SAMPLES,4);
        if(gallery||smoke)glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        GLFWwindow* window=glfwCreateWindow(1280,800,"THE QUIET LEVEL",nullptr,nullptr);
        if(!window)throw std::runtime_error("OpenGL 3.3 window creation failed");
        glfwSetWindowSizeLimits(window,960,640,GLFW_DONT_CARE,GLFW_DONT_CARE);
        glfwMakeContextCurrent(window);glfwSwapInterval(gallery||smoke?0:1);
        if(!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))throw std::runtime_error("GLAD initialization failed");
        std::cout<<"GPU: "<<glGetString(GL_RENDERER)<<" / "<<glGetString(GL_VERSION)<<'\n';
        GLuint sceneProgram=loadProgram(shaderDir,"scene"),overlayProgram=loadProgram(shaderDir,"overlay");
        World world(seed);Mesh mesh;std::vector<Light> lights;buildScene(world,mesh,lights);mesh.upload();
        Camera camera;
        // Face the first open passage rather than an arbitrary wall.
        for(int d=0;d<4;d++)if(!(world.cells[0].walls&(1<<d))) {camera.yaw=float(d*90-90);break;}
        glfwSetWindowUserPointer(window,&camera);glfwSetCursorPosCallback(window,mouseCallback);glfwSetScrollCallback(window,scrollCallback);
        if(!gallery&&!smoke)glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
        Overlay ui;ui.init();glEnable(GL_DEPTH_TEST);glEnable(GL_MULTISAMPLE);
        bool help=true;std::array<bool,GLFW_KEY_LAST+1> previous{};std::array<bool,CELL_COUNT> visited{};
        auto pressed=[&](int key){bool now=glfwGetKey(window,key)==GLFW_PRESS;bool result=now&&!previous[key];previous[key]=now;return result;};
        double last=glfwGetTime(),titleAt=last;int frames=0,frame=0;float fps=0;
        struct Shot {int x,z;float yaw,pitch,offsetZ=0;};
        // Choose views by actual geometry, not by arbitrary room numbers.
        auto viewLength=[&](int a,int d) {
            int length=0;
            while(!(world.cells[a].walls&(1<<d))) {length++;a+=DZ[d]*N+DX[d];}
            return length;
        };
        auto shotAt=[&](int a,float turn=8.0f) {
            int best=0,bestLength=-1;
            for(int d=0;d<4;d++) {
                int length=viewLength(a,d);
                if(length>bestLength) {bestLength=length;best=d;}
            }
            return Shot{a%N,a/N,float(best*90-90)+turn,-3.0f};
        };
        int junction=0,ramp=3*N,dim=0,cold=6,longest=0,longDirection=0,longLength=-1,junctionScore=-1,coldScore=-1;
        for(int a=0;a<CELL_COUNT;a++) {
            int degree=0,span=0;
            for(int d=0;d<4;d++) {
                degree+=!(world.cells[a].walls&(1<<d));int len=viewLength(a,d);span=std::max(span,len);
                if(len>longLength&&a%N<6) {longLength=len;longest=a;longDirection=d;}
            }
            if(degree>=3&&span>junctionScore&&a%N<6) {junction=a;junctionScore=span;}
            if(a/N==3&&a%N<6&&!(world.cells[a].walls&4))ramp=a;
            if(a%N==3&&a/N==7)dim=a;
            if(a%N>=6&&span>coldScore) {cold=a;coldScore=span;}
        }
        std::vector<Shot> shots={shotAt(0),shotAt(junction,16),Shot{ramp%N,3,98,-8,-1.5f},shotAt(dim,18),shotAt(cold),Shot{longest%N,longest/N,float(longDirection*90-90)+3,-2}};
        const char* names[]={"01_entry","02_turns","03_ramp","04_dim_service","05_cold_annex","06_deep_fog"};
        std::ostringstream metadata;
        if(gallery) {files::create_directories(capture);metadata<<"file,seed,x,y,z,yaw,pitch\n";help=false;}
        while(!glfwWindowShouldClose(window)) {
            double now=glfwGetTime();float elapsed=float(now-last),dt=std::min(elapsed,.05f);last=now;
            if(elapsed>.00001f)fps=fps>0?fps*.85f+.15f/elapsed:1.0f/elapsed;
            glfwPollEvents();
            if(glfwGetKey(window,GLFW_KEY_ESCAPE)==GLFW_PRESS)glfwSetWindowShouldClose(window,true);
            if(pressed(GLFW_KEY_F1))help=!help;
            if(pressed(GLFW_KEY_TAB)) {camera.captured=!camera.captured;camera.first=true;glfwSetInputMode(window,GLFW_CURSOR,camera.captured?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);}
            if(pressed(GLFW_KEY_R)&&!gallery&&!smoke) {
                world=World(randomSeed());mesh.destroy();mesh.vertices.clear();lights.clear();buildScene(world,mesh,lights);mesh.upload();
                camera.position={S*.5f,EYE,S*.5f};visited.fill(false);
            }
            if(gallery) {
                const Shot& shot=shots[size_t(frame)/3];
                float x=(shot.x+.5f)*S,z=(shot.z+.5f)*S+shot.offsetZ;
                camera.position={x,ground(z)+EYE,z};camera.yaw=shot.yaw;camera.pitch=shot.pitch;
            } else if(camera.captured) {
                float angle=glm::radians(camera.yaw);V2 forward(cos(angle),sin(angle)),right(-forward.y,forward.x),delta(0);
                if(glfwGetKey(window,GLFW_KEY_W)==GLFW_PRESS)delta+=forward;
                if(glfwGetKey(window,GLFW_KEY_S)==GLFW_PRESS)delta-=forward;
                if(glfwGetKey(window,GLFW_KEY_D)==GLFW_PRESS)delta+=right;
                if(glfwGetKey(window,GLFW_KEY_A)==GLFW_PRESS)delta-=right;
                if(glm::length(delta)>.01f)delta=glm::normalize(delta);
                float speed=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS?3.5f:2.15f;
                V2 moved=world.move({camera.position.x,camera.position.z},delta*(speed*dt));
                camera.position={moved.x,ground(moved.y)+EYE,moved.y};
            }
            int cell=int(camera.position.z/S)*N+int(camera.position.x/S);visited[std::clamp(cell,0,CELL_COUNT-1)]=true;
            frames++;
            if(now-titleAt>=.4) {
                fps=float(frames/(now-titleAt));frames=0;titleAt=now;
                std::ostringstream title;title<<"THE QUIET LEVEL | "<<int(fps)<<" FPS | ("<<std::fixed<<std::setprecision(2)<<camera.position.x<<", "<<camera.position.y<<", "<<camera.position.z<<") | Seed "<<world.seed;
                glfwSetWindowTitle(window,title.str().c_str());
            }
            int width,height;glfwGetFramebufferSize(window,&width,&height);if(width<=0||height<=0)continue;
            glViewport(0,0,width,height);glClearColor(.10f,.11f,.08f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glUseProgram(sceneProgram);
            glm::mat4 vp=glm::perspective(glm::radians(camera.fov),float(width)/height,.055f,100.0f)*glm::lookAt(camera.position,camera.position+camera.front(),V3(0,1,0));
            glUniformMatrix4fv(glGetUniformLocation(sceneProgram,"viewProjection"),1,GL_FALSE,glm::value_ptr(vp));
            glUniform3fv(glGetUniformLocation(sceneProgram,"cameraPosition"),1,glm::value_ptr(camera.position));
            glUniform1f(glGetUniformLocation(sceneProgram,"time"),gallery?12.0f:float(now));
            std::array<GLint,CELL_COUNT> wallBits;
            for(int i=0;i<CELL_COUNT;i++)wallBits[i]=world.cells[i].walls;
            glUniform1iv(glGetUniformLocation(sceneProgram,"cellWalls"),CELL_COUNT,wallBits.data());
            std::vector<int> order(lights.size());std::iota(order.begin(),order.end(),0);
            std::sort(order.begin(),order.end(),[&](int a,int b){return glm::distance(lights[a].position,camera.position)<glm::distance(lights[b].position,camera.position);});
            std::array<V3,32> lp,lc;
            for(int i=0;i<32;i++) {lp[i]=lights[order[i]].position;lc[i]=lights[order[i]].color;}
            glUniform1i(glGetUniformLocation(sceneProgram,"lightCount"),32);
            glUniform3fv(glGetUniformLocation(sceneProgram,"lightPosition"),32,glm::value_ptr(lp[0]));
            glUniform3fv(glGetUniformLocation(sceneProgram,"lightColor"),32,glm::value_ptr(lc[0]));
            mesh.draw();
            hud(ui,world,camera,width,height,fps,help,int(std::count(visited.begin(),visited.end(),true)));ui.draw(overlayProgram,width,height);
            if(gallery&&frame%3==2) {
                int k=frame/3;auto file=capture/(std::string(names[k])+".ppm");saveScreenshot(file,width,height);
                metadata<<names[k]<<".png,"<<seed<<','<<camera.position.x<<','<<camera.position.y<<','<<camera.position.z<<','<<camera.yaw<<','<<camera.pitch<<'\n';
            }
            if(pressed(GLFW_KEY_F12))saveScreenshot(capture/("manual_"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".ppm"),width,height);
            GLenum error=glGetError();if(error!=GL_NO_ERROR)throw std::runtime_error("OpenGL error "+std::to_string(error));
            glfwSwapBuffers(window);frame++;
            if((gallery&&frame>=18)||(smoke&&frame>=30))break;
        }
        std::cout<<"Seed "<<world.seed<<" | cells "<<world.reachable()<<" | passages "<<world.passages<<" | branches "<<world.branches<<" | frames "<<frame<<" | GL errors 0\n";
        if(gallery)files::write(capture/"capture_metadata.csv",metadata.str());
        mesh.destroy();ui.destroy();glDeleteProgram(sceneProgram);glDeleteProgram(overlayProgram);glfwDestroyWindow(window);glfwTerminate();return 0;
    } catch(const std::exception& e) {std::cerr<<"ERROR: "<<e.what()<<'\n';glfwTerminate();return 1;}
}
