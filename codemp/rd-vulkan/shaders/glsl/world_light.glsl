// Maps and directional irradiance are in BSP coordinates. The camera basis
// converts reconstructed view-space points into this fixed reference frame.
layout(std430,set=2,binding=0) readonly buffer WorldTransport {
    vec4 eyeSun, rightGI, downAxis, forwardAxis;
    vec4 lightU,lightV,lightZ,volumeGrid;
    vec4 split[3];
    vec4 controls;
    vec4 prevEye,prevRight,prevDown,prevForward;
    vec4 energy[6912];
    vec4 lampOrigin[2],lampTint[2];
    float lampDepth[512];
    float heights[];
} rt;
vec3 worldDirection(vec3 v) {
    return v.x*rt.rightGI.xyz+v.y*rt.downAxis.xyz+v.z*rt.forwardAxis.xyz;
}
vec2 solarVisibility(vec3 p,float cosine) {
    vec3 lp=vec3(dot(rt.lightU.xyz,p),dot(rt.lightV.xyz,p),dot(rt.lightZ.xyz,p));
    vec2 result=vec2(0);
    float remaining=1.0;
    for(int i=0;i<3;i++) {
        vec4 info=rt.split[i];
        int size=i==2?1024:512;
        vec2 st=(lp.xy-info.xy)/info.z-0.5;
        float border=min(min(st.x,st.y),float(size-1)-max(st.x,st.y));
        if(border<1.0) continue;
        ivec2 ij=ivec2(floor(st));
        vec2 f=fract(st);
        vec2 visibility=vec2(0);
        float bias=0.35+info.z*(0.22+min(2.5,0.65*(1.0-cosine)/max(cosine,0.1)));
        for(int y=-1;y<=2;y++)for(int x=-1;x<=2;x++) {
            ivec2 texel=clamp(ij+ivec2(x,y),ivec2(0),ivec2(size-1));
            float z=rt.heights[int(info.w)+texel.y*size+texel.x];
            vec2 weight=max(vec2(0.0),2.0-abs(vec2(x,y)-f));
            float visible=step(z,lp.z+bias);
            visibility+=vec2(visible,(1.0-visible)*float(floatBitsToUint(z)&1u))*weight.x*weight.y;
        }
        float blend=i==2?1.0:smoothstep(1.0,34.0,border);
        result+=remaining*blend*visibility*(1.0/16.0);
        remaining*=1.0-blend;
        if(remaining<0.0001)break;
    }
    return result;
}
vec3 irradiance(vec3 p,vec3 n) {
    vec3 g=(p+n*5.0-rt.volumeGrid.xyz)/rt.volumeGrid.w;
    vec3 bounds=min(g,vec3(11,11,7)-g);
    float edge=smoothstep(0.0,1.0,min(bounds.x,min(bounds.y,bounds.z)));
    if(edge<=0.0)return vec3(0);
    ivec3 cell=clamp(ivec3(floor(g)),ivec3(0),ivec3(10,10,6));
    vec3 f=fract(g);
    vec3 result=vec3(0);
    float total=0.0;
    for(int k=0;k<8;k++) {
        ivec3 d=ivec3(k&1,(k>>1)&1,(k>>2)&1);
        ivec3 q=cell+d;
        int idx=6*(q.x+12*(q.y+12*q.z));
        vec3 delta=vec3(q)-g;
        float dist=length(delta);
        vec3 dir=delta/max(0.0001,dist);
        vec3 w=mix(1.0-f,f,vec3(d));
        vec3 rgb=vec3(0);float reach=0.0;
        for(int j=0;j<3;j++) {
            rgb+=rt.energy[idx+2*j+int(n[j]<0.0)].rgb*(n[j]*n[j]);
            reach+=rt.energy[idx+2*j+int(dir[j]>0.0)].a*(dir[j]*dir[j]);
        }
        float visibility=1.0-smoothstep(reach+6.0,reach+44.0,dist*rt.volumeGrid.w);
        float weight=w.x*w.y*w.z*visibility*smoothstep(-0.4,0.22,dot(n,dir));
        if(reach>0.0){result+=weight*rgb;total+=weight;}
    }
    return edge*result/max(0.22,total);
}
vec3 transport(vec3 color,vec3 point,vec3 normal) {
    if(rt.controls.w<0.5)return color;
    vec3 p=rt.eyeSun.xyz+worldDirection(point);
    vec3 n=worldDirection(normal);
    float cosine=clamp(dot(n,rt.lightZ.xyz),0.0,1.0);
    float y=dot(color,vec3(.2126,.7152,.0722));
    float diffuseMask=1.0-smoothstep(0.55,0.98,y);
    vec3 albedo=sqrt(max(color,vec3(0.0)));
    if(rt.eyeSun.w>0.0 && cosine>0.001) {
        vec2 sun=solarVisibility(p+n*0.55,cosine);
        if(rt.controls.x==2.0)return vec3(sun.y,sun.x,0.0)*0.45;
        float visibility=sun.x;
        float baked=0.11*(1.0-visibility)+0.53*sun.y;
        color*=1.0-min(0.75,baked*sqrt(cosine)*rt.eyeSun.w);
        vec3 direct=vec3(1.0,0.91,0.78)*visibility*cosine;
        color+=diffuseMask*rt.eyeSun.w*albedo*0.32*direct*max(vec3(0),1.0-color*1.6);
    }
    if(rt.rightGI.w>0.0)
        color+=irradiance(p,n)*albedo*rt.rightGI.w*diffuseMask*0.32*max(vec3(0),1.0-color*1.6);
    return color;
}
