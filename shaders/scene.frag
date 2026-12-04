#version 330 core
in vec3 position;
in vec3 normal;
in vec2 uv;
flat in int material;
out vec4 color;
uniform vec3 cameraPosition;
uniform float time;
uniform int lightCount;
uniform vec3 lightPosition[32];
uniform vec3 lightColor[32];
uniform int cellWalls[81];
float hash(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
float noise(vec2 p) {
    vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.0),f.x),f.y);
}
float fbm(vec2 p) { return noise(p)*0.6+noise(p*2.13)*0.28+noise(p*4.31)*0.12; }
float floorHeight(float z) { return clamp((z-14.4)/4.8,0.0,1.0)*0.95; }
// A 2D DDA checks the same maze edges used by collision; lights do not pass through walls.
float visibility(vec3 surface,vec3 light,vec3 n) {
    vec2 start=(surface+n*0.025).xz, delta=light.xz-start;
    ivec2 cell=ivec2(floor(start/4.8)), target=ivec2(floor(light.xz/4.8));
    ivec2 direction=ivec2(delta.x>=0.0?1:-1,delta.y>=0.0?1:-1);
    vec2 inv=1.0/max(abs(delta),vec2(0.00001));
    vec2 boundary=(vec2(cell)+vec2(direction.x>0?1.0:0.0,direction.y>0?1.0:0.0))*4.8;
    vec2 next=abs(boundary-start)*inv;
    for(int stepIndex=0;stepIndex<20;stepIndex++) {
        if(cell.x<0||cell.y<0||cell.x>=9||cell.y>=9) return 0.0;
        if(all(equal(cell,target)))return 1.0;
        int bits=cellWalls[cell.y*9+cell.x];
        if(next.x<next.y) {
            int mask=direction.x>0?2:8;
            if((bits&mask)!=0)return 0.0;
            cell.x+=direction.x;next.x+=4.8*inv.x;
        } else {
            int mask=direction.y>0?4:1;
            if((bits&mask)!=0)return 0.0;
            cell.y+=direction.y;next.y+=4.8*inv.y;
        }
    }
    return 0.0;
}
void main() {
    vec3 n=normalize(normal), base; float rough=1.0;
    float grain=hash(floor(uv*260.0));
    float stain=fbm(uv*0.68);
    bool annex=position.x>=28.8;
    if(material==0) {
        float fiber=0.75+0.22*grain+0.03*sin(uv.x*380.0);
        base=vec3(0.30,0.255,0.14)*fiber*mix(0.58,1.12,stain);
        if(annex) base*=vec3(0.72,0.95,1.13);
        if(position.z>14.4&&position.z<19.2) {
            float band=abs(fract(position.z*0.85+abs(fract(position.x/4.8)-0.5)*0.5)-0.5);
            float marking=1.0-smoothstep(0.026,0.045,band);
            base=mix(base,vec3(0.49,0.39,0.16),marking*0.45);
        }
    } else if(material==1) {
        float stripe=0.5+0.5*cos(uv.x*52.36);
        float motif=pow(abs(sin(uv.x*13.09)*sin(uv.y*13.09)),12.0);
        base=mix(vec3(0.61,0.54,0.29),vec3(0.70,0.64,0.39),stripe*0.33);
        base-=vec3(0.075,0.067,0.03)*motif;
        base*=mix(0.72,1.07,stain)*(0.96+0.07*grain);
        float localY=position.y-floorHeight(position.z);
        base*=mix(0.58,1.0,smoothstep(0.0,0.36,localY));
        base*=mix(1.0,0.70,smoothstep(2.55,3.05,localY));
        if(annex) base=mix(base,vec3(0.44,0.52,0.48),0.65);
    } else if(material==2) {
        vec2 tile=fract(uv/0.9);
        float grid=step(0.018,min(min(tile.x,tile.y),min(1.0-tile.x,1.0-tile.y)));
        base=mix(vec3(0.16,0.17,0.14),vec3(0.66,0.65,0.52),grid);
        base*=0.87+0.13*noise(uv*10.0);
    } else if(material==3) base=vec3(0.24,0.22,0.13);
    else if(material==4) {
        float tube=0.92+0.08*cos(uv.x*33.0);
        base=annex?vec3(0.60,0.83,0.89):vec3(1.0,0.91,0.65);
        ivec2 cell=ivec2(floor(position.xz/4.8));
        bool dim=(cell.x*13+cell.y*7)%11==3||(cell.x>=2&&cell.x<=4&&cell.y>=6);
        color=vec4(base*tube*(dim?0.36:1.0),1); return;
    } else if(material==5) base=vec3(0.23,0.24,0.20);
    else if(material==6) base=vec3(0.17,0.19,0.16)*(0.8+0.2*noise(uv*7.0));
    else base=vec3(0.50,0.57,0.38);
    vec3 illumination=vec3(0.095,0.09,0.065);
    for(int i=0;i<lightCount;i++) {
        vec3 delta=lightPosition[i]-position;
        float d=length(delta);
        if(d>17.0)continue;
        float diffuse=max(dot(n,delta/max(d,0.001)),0.0);
        float breath=1.0+0.025*sin(time*0.55+float(i)*1.7);
        if(diffuse>0.001) illumination+=lightColor[i]*diffuse*breath*visibility(position,lightPosition[i],n)*3.3/(1.0+0.22*d+0.20*d*d);
    }
    vec3 lit=base*illumination;
    float distanceToEye=length(cameraPosition-position);
    float fog=1.0-exp(-pow(distanceToEye*0.038,1.65));
    lit=mix(lit,vec3(0.125,0.132,0.102),clamp(fog,0.0,0.94));
    lit=vec3(1.0)-exp(-lit*1.35);
    lit=pow(lit,vec3(1.0/2.2));
    color=vec4(lit,1.0);
}
