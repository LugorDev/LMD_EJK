#version 450
#extension GL_GOOGLE_include_directive : enable
#include "world_light.glsl"
layout(set = 0, binding = 0) uniform sampler2D depthImage;
layout(set=1,binding=0) uniform sampler2D scene;
layout(set=3,binding=0) uniform sampler2D oldScene;
layout(set=4,binding=0) uniform sampler2D oldDepth;
layout(push_constant) uniform AOParams {
    layout(offset = 64) vec4 projection;
    layout(offset = 80) vec4 keyLight;
    layout(offset = 96) vec4 sun;
    layout(offset = 112) vec4 worldUp;
};
layout(location = 0) out vec4 out_color;

float depthAt(ivec2 p, ivec2 extent) {
    float depth = texelFetch(depthImage, clamp(p, ivec2(0), extent - 1), 0).r;
    return -projection.y / max(-projection.x - depth, 1e-6);
}

vec3 relativePoint(ivec2 p, ivec2 offset, ivec2 extent, float center) {
    float z = depthAt(p + offset, extent);
    vec2 ray = (vec2(p) + 0.5 - vec2(extent) * 0.5) / projection.z;
    return vec3(ray * (z - center) + vec2(offset) * z / projection.z, z - center);
}

// Short rays only. Screen depth cannot distinguish thin objects from distant walls.
float contact(ivec2 p, ivec2 extent, float center, vec3 n, vec3 lightDir, float reach) {
    float facing = dot(n, lightDir);
    if (facing <= 0.0 || center >= 900.0) return 0.0;
    vec2 origin = vec2(p) + 0.5 - vec2(extent) * 0.5;
    float shadow = 0.0;
    for (int i = 1; i <= 12; ++i) {
        float t = float(i) / 12.0;
        vec3 ray = n * (0.25 + center * 0.001) + lightDir * (reach * t*t + 1.0);
        float z = center + ray.z;
        if (z < 4.0) break;
        vec2 shift = (ray.xy * projection.z - origin * ray.z) / z;
        ivec2 q = p + ivec2(round(shift));
        ivec2 edge = min(q, extent - q - 1);
        if (min(edge.x,edge.y) < 0) break;
        float hit = z - depthAt(q, extent);
        float weight = smoothstep(0.1, 0.6, hit) * (1.0 - smoothstep(2.0, 5.0, hit));
        weight *= smoothstep(0.0, 12.0, float(min(edge.x,edge.y)));
        shadow = max(shadow, weight * (1.0 - t*t));
    }
    return shadow * smoothstep(0.0,0.35,facing) * (1.0 - smoothstep(500.0,900.0,center));
}

float luminance(vec3 c) { return dot(c,vec3(0.2126,0.7152,0.0722)); }
vec3 sampleScene(vec2 uv) { return textureLod(scene,uv,0.0).rgb; }

// Narrow edge search along the local tangent. Reject candidates outside
// the neighbourhood's luminance range to preserve small emissive details.
vec3 resolveEdge(vec2 uv,vec2 px,vec3 c,float amount) {
    if(amount<=0.0) return c;
    float nw=luminance(sampleScene(uv-px));
    float ne=luminance(sampleScene(uv+vec2(px.x,-px.y)));
    float sw=luminance(sampleScene(uv+vec2(-px.x,px.y)));
    float se=luminance(sampleScene(uv+px));
    float lo=min(luminance(c),min(min(nw,ne),min(sw,se)));
    float hi=max(luminance(c),max(max(nw,ne),max(sw,se)));
    if(hi-lo<max(0.035,0.10*hi)) return c;
    vec2 d=vec2(sw+se-nw-ne,nw+sw-ne-se);
    d=px*clamp(d/(min(abs(d.x),abs(d.y))+max(0.01,(nw+ne+sw+se)*0.03)),vec2(-6),vec2(6));
    vec3 a=0.5*(sampleScene(uv+d/6.0)+sampleScene(uv-d/6.0));
    vec3 b=0.5*a+0.25*(sampleScene(uv+d*0.5)+sampleScene(uv-d*0.5));
    return mix(c,luminance(b)<lo || luminance(b)>hi ? a:b,amount);
}

vec3 finishColor(vec3 c,float amount) {
    vec3 x=max(c,vec3(0));
    vec3 over=max(x-0.72,vec3(0));
    vec3 film=x-over+over/(1.0+over*1.35);
    film+=0.038*film*(1.0-film);
    return mix(c,film,amount);
}

// Filter visibility at texel centers. Blend across the same atlas
// boundaries as solid shadows. Missing coverage contributes no sunlight.
float airVisibility(vec3 lp) {
    float remain=1.0, sum=0.0;
    for(int i=0;i<3;i++) {
        vec4 info=rt.split[i];
        if(!(info.z>0.0))continue;
        int width=i==2?1024:512;
        vec2 st=(lp.xy-info.xy)/info.z;
        float border=min(min(st.x,st.y),float(width)-max(st.x,st.y));
        if(!(border>0.0))continue;
        // Compare first, then interpolate. A depth average would create
        // fictitious occluders between leaves and distant walls.
        vec2 tap=clamp(st-0.5,vec2(0.0),vec2(width-1));
        ivec2 ij=min(ivec2(tap),ivec2(width-2));
        vec2 f=tap-vec2(ij);
        int index=int(info.w)+ij.y*width+ij.x;
        if(index<0 || index>=rt.heights.length()-width-1)continue;
        vec4 z=vec4(rt.heights[index],rt.heights[index+1],
                    rt.heights[index+width],rt.heights[index+width+1]);
        float w=remain*smoothstep(0.0,i==2?6.0:18.0,border);
        float softness=max(0.6,info.z*0.75);
        vec4 vis=smoothstep(-softness,softness,lp.z-z);
        sum+=w*mix(mix(vis.x,vis.y,f.x),mix(vis.z,vis.w,f.x),f.y);
        remain-=w;
        if(remain<0.001)break;
    }
    return sum;
}

vec3 sunMist(vec3 color,vec3 point,float amount) {
    float reach=min(length(point),1800.0);
    if(reach<36.0 || amount<=0.0)return color;
    vec3 dir=worldDirection(normalize(point));
    mat3 basis=transpose(mat3(rt.lightU.xyz,rt.lightV.xyz,rt.lightZ.xyz));
    vec3 start=basis*rt.eyeSun.xyz;
    vec3 stepDir=basis*dir;
    float mu=clamp(stepDir.z,-1.0,1.0);
    // Bounded forward scattering. Sample between eye and first surface,
    // concentrating steps near the camera without animated noise.
    float phase=0.30+0.70*pow(max(mu,0.0),4.0);
    float path=0.0;
    float last=0.0;
    for(int j=1;j<=12;j++) {
        float f=float(j)/12.0;
        float t=reach*f*(0.6+0.4*f);
        float mid=(last+t)*0.5;
        float visible=airVisibility(start+stepDir*mid);
        path+=(t-last)*visible*exp(-mid*0.00072);
        last=t;
    }
    float light=amount*phase*(1.0-exp(-path*0.00033))*smoothstep(36.0,120.0,reach);
    return color+light*vec3(1.0,0.875,0.68)*clamp(1.0-color,0.0,1.0);
}

// Depth-filter the four visibility tests, not the depths themselves.
// Interpolated depths would create a false sloping wall behind a door.
float beamVisibility(int slot,vec2 slopes,float z) {
    vec2 grid=clamp(slopes*6.4+7.5,vec2(0),vec2(15));
    ivec2 cell=min(ivec2(grid),ivec2(14));
    vec2 w=grid-vec2(cell);
    int base=slot*256+cell.y*16+cell.x;
    vec4 depth=vec4(rt.lampDepth[base],rt.lampDepth[base+1],
                    rt.lampDepth[base+16],rt.lampDepth[base+17]);
    vec4 v=smoothstep(vec4(z-1.0),vec4(z+1.0),depth);
    return mix(mix(v.x,v.y,w.x),mix(v.z,v.w,w.x),w.y);
}
vec3 lampMist(vec3 point) {
    vec3 dir=worldDirection(normalize(point));
    float stop=length(point);
    vec3 scatter=vec3(0);
    int count=clamp(int(rt.downAxis.w),0,2);
    for(int i=0;i<count;i++) {
        vec3 offset=rt.eyeSun.xyz-rt.lampOrigin[i].xyz;
        float radius=rt.lampOrigin[i].w;
        float along=-dot(offset,dir);
        float discr=along*along+radius*radius-dot(offset,offset);
        if(discr<=0.0 || radius<=1.0)continue;
        float halfSpan=sqrt(discr);
        float start=max(2.0,along-halfSpan);
        float end=min(stop,along+halfSpan);
        if(end<=start)continue;
        // A ray can enter the bounding sphere while missing the downlight.
        // Enclose the whole segment in the axial range of the widest cone.
        // tan(acos(0.63)) < 1.24. Keep a margin for float cancellation.
        float zMax=max(-offset.z-dir.z*start,-offset.z-dir.z*end);
        if(zMax<1.99)continue;
        float planar2=dot(dir.xy,dir.xy);
        if(planar2>1e-8) {
            float t=clamp(-dot(offset.xy,dir.xy)/planar2,start,end);
            vec2 closest=offset.xy+dir.xy*t;
            float bound=1.24*zMax+0.05;
            if(dot(closest,closest)>bound*bound)continue;
        }
        float stepSize=(end-start)/8.0;
        float sum=0.0;
        for(int j=0;j<8;j++) {
            // Reduce the near-eye veil when standing inside a shaft.
            // Keep the full beam visible from across the room.
            float travel=start+(float(j)+0.5)*stepSize;
            vec3 q=offset+dir*travel;
            float z=-q.z;
            if(z<2.0)continue;
            float d2=dot(q,q);
            float cone=smoothstep(0.63,0.95,z*inversesqrt(d2));
            if(cone<=0.0)continue;
            float falloff=max(0.0,1.0-d2/(radius*radius));
            float nearWeight=smoothstep(0.0,min(radius*0.32,96.0),travel);
            sum+=nearWeight*cone*cone*falloff*falloff*beamVisibility(i,q.xy/z,z);
        }
        scatter+=rt.lampTint[i].rgb*rt.lampTint[i].w*sum*(stepSize/radius);
    }
    return scatter*rt.forwardAxis.w;
}

// Static water surfaces use the last 256x256 floats of the transport
// buffer. Require all four samples so filtering cannot cross a dry bank.
float waterDistance(vec2 uv) {
    int first=rt.heights.length()-65536;
    if(first<0)return 0.0;
    vec2 grid=uv*256.0-0.5;
    if(any(lessThan(grid,vec2(0))) || any(greaterThanEqual(grid,vec2(255))))return 0.0;
    ivec2 ij=ivec2(grid);
    int index=first+ij.y*256+ij.x;
    vec4 invZ=vec4(rt.heights[index],rt.heights[index+1],
                   rt.heights[index+256],rt.heights[index+257]);
    if(any(lessThanEqual(invZ,vec4(0.0))))return 0.0;
    vec2 w=fract(grid);
    vec2 rows=mix(invZ.xz,invZ.yw,w.x);
    return 1.0/max(1e-8,mix(rows.x,rows.y,w.y));
}

// The scene copy includes the map's own transparent water pass. Apply
// differential displacement, retaining the already integrated lighting.
vec4 reflection(vec3 start,vec3 normal,ivec2 extent);
vec3 waterColumn(vec3 color,vec2 uv,ivec2 extent,float bottom,float top,
                 float wet,float sky,vec3 probe) {
    vec2 size=vec2(extent);
    vec3 ray=vec3((uv-0.5)*size/projection.z,1.0);
    vec3 dir=worldDirection(ray);
    if(dir.z>=-0.025)return color;
    float thickness=(bottom-top)*length(ray);
    float shore=smoothstep(0.75,12.0,thickness);
    float weight=rt.lightU.w*shore*(1.0-smoothstep(1350.0,2700.0,top));
    if(weight<=0.0)return color;
    vec3 point=rt.eyeSun.xyz+dir*top;
    float time=rt.lightV.w;
    // Moving wave slopes in map space, projected into the current view.
    vec2 u=vec2(0.8,0.6),v=vec2(-0.6,0.8);
    vec2 slopes=u*cos(dot(point.xy,u)*0.065-time*1.35)
               +0.48*v*cos(dot(point.xy,v)*0.132+time*1.83);
    vec3 perturb=vec3(slopes,0.0);
    vec2 screen=vec2(dot(perturb,rt.rightGI.xyz),dot(perturb,rt.downAxis.xyz));
    float path=clamp(thickness/(top+thickness),0.0,0.45);
    vec2 bent=uv+screen*projection.z/size*(0.032*path*shore);
    float nextTop=waterDistance(bent);
    if(nextTop>0.0) {
        float nextZ=depthAt(ivec2(bent*size),extent);
        float valid=smoothstep(1.0,9.0,nextZ-nextTop)*
            (1.0-smoothstep(0.02,0.09,abs(nextTop-top)/max(top,1.0)));
        // No foreground silhouettes dragged through the shoreline.
        vec3 delta=clamp(sampleScene(bent)-sampleScene(uv),-0.22,0.22);
        color=max(vec3(0.0),color+delta*valid*0.68*weight);
    }
    vec3 transmission=exp(-min(thickness,300.0)*vec3(0.0058,0.0025,0.0016));
    vec3 tint=vec3(0.042,0.146,0.156)*clamp(luminance(color)*2.5,0.0,1.0);
    float protect=1.0-smoothstep(0.62,0.96,luminance(color));
    color=mix(color,color*transmission+tint*(1.0-transmission),0.54*weight*protect);
    // Reflect at the water interface, never the opaque floor underneath.
    // Use the refraction waves for both paths and damp distant subpixel slopes.
    float strength=wet*rt.controls.z*weight*protect;
    if(strength>0.0) {
        vec3 N=normalize(vec3(-slopes*mix(0.038,0.008,smoothstep(220.0,1100.0,top)),1.0));
        vec3 I=normalize(dir);
        float cosine=clamp(-dot(I,N),0.0,1.0);
        vec3 R=reflect(I,N);
        float fresnel=0.0204+0.9796*pow(1.0-cosine,5.0);
        float amount=strength*min(0.52,fresnel)*smoothstep(0.0,0.08,R.z);
        if(amount>0.0) {
            // Far or missing rays get a bounded, low-frequency sky and BSP
            // estimate. A dark probe alone cannot turn the surface black.
            vec3 air=mix(vec3(0.58,0.66,0.74),vec3(0.25,0.39,0.56),clamp(R.z,0.0,1.0));
            vec3 environment=mix(mix(color,probe,0.35),air,sky);
            float nearWeight=1.0-smoothstep(480.0,820.0,top);
            if(nearWeight>0.0) {
                vec3 normalView=vec3(dot(N,rt.rightGI.xyz),dot(N,rt.downAxis.xyz),dot(N,rt.forwardAxis.xyz));
                vec4 hit=reflection(ray*top,normalView,extent);
                environment=mix(environment,hit.rgb,nearWeight*hit.a);
            }
            color=mix(color,environment,amount);
        }
    }
    return color;
}

// Trace reflected view rays in linear depth and fade out missing data.
vec4 reflection(vec3 start,vec3 normal,ivec2 extent) {
    vec3 dir=reflect(normalize(start),normal);
    vec3 origin=start+normal*1.2;
    vec2 size=vec2(extent);
    float previous=0.0;
    for(int i=1;i<=24;i++) {
        float t=float(i*i)*0.95+float(i);
        vec3 q=origin+dir*t;
        if(q.z<6.0) break;
        vec2 uv=0.5+(q.xy/q.z)*projection.z/size;
        vec2 border=min(uv,1.0-uv);
        if(min(border.x,border.y)<0.002) break;
        float gap=q.z-depthAt(ivec2(uv*size),extent);
        if(gap>0.0 && previous<=0.0 && i>=3) {
            float low=float((i-1)*(i-1))*0.95+float(i-1), high=t;
            for(int j=0;j<6;j++) {
                float mid=0.5*(low+high);
                vec3 r=origin+dir*mid;
                uv=0.5+(r.xy/r.z)*projection.z/size;
                gap=r.z-depthAt(ivec2(uv*size),extent);
                if(gap>0.0) high=mid; else low=mid;
            }
            // The coarse endpoint can be tens of units past the surface. In
            // optics mode use the refined hit for both screen and distance fades.
            float optics = rt.controls.w>0.5 ? rt.controls.z : 0.0;
            float hitDistance = mix(t,0.5*(low+high),optics);
            border = mix(border,min(uv,1.0-uv),optics);
            float confidence=(1.0-smoothstep(2.0,9.0,abs(gap)))*
                smoothstep(0.005,0.11,min(border.x,border.y))*(1.0-smoothstep(370.0,570.0,hitDistance));
            if(confidence<=0.0) return vec4(0);
            vec2 blur=vec2(0.65,1.5+min(2.5,hitDistance*0.005))/size;
            vec3 middle=sampleScene(uv);
            vec3 lo=sampleScene(uv-blur),hi=sampleScene(uv+blur);
            vec3 filtered=0.5*middle+0.25*(lo+hi);
            if(optics>0.0) {
                // Keep foreground silhouettes from smearing into distant
                // reflected walls. Use the refined crossing for edge fade.
                float z0=depthAt(ivec2(uv*size),extent);
                float dz=max(1.0,z0*0.012);
                float dl=abs(depthAt(ivec2((uv-blur)*size),extent)-z0);
                float dh=abs(depthAt(ivec2((uv+blur)*size),extent)-z0);
                vec2 w=1.0-smoothstep(vec2(dz),vec2(3.0*dz),vec2(dl,dh));
                vec3 resolved=(2.0*middle+w.x*lo+w.y*hi)/(2.0+w.x+w.y);
                filtered=mix(filtered,resolved,rt.controls.z);
                vec2 edge=min(uv,1.0-uv);
                confidence*=mix(1.0,smoothstep(0.0,0.035,min(edge.x,edge.y)),rt.controls.z);
            }
            return vec4(filtered,confidence);
        }
        previous=gap;
    }
    return vec4(0);
}

// One previous unfiltered sample only. No recursive image feedback. Rebuild
// the bilinear footprint from depth-matched texels so a foreground edge
// cannot borrow color from a newly exposed wall behind it.
vec3 stableEdge(vec3 current,vec3 pos,ivec2 p,ivec2 size,vec4 depthDelta) {
    if(rt.prevForward.w<=0.0 || pos.z<16.0 || pos.z>4096.0)return current;
    vec3 relative=(rt.eyeSun.xyz-rt.prevEye.xyz)+worldDirection(pos);
    float z=dot(relative,rt.prevForward.xyz);
    if(z<4.0)return current;
    vec2 old=vec2(dot(relative,rt.prevRight.xyz),dot(relative,rt.prevDown.xyz))*
        (rt.prevEye.w/z)+vec2(size)*0.5-0.5;
    if(any(lessThan(old,vec2(0))) || any(greaterThanEqual(old,vec2(size-1))))return current;
    float movement=length(old-vec2(p));
    if(movement<0.015 || movement>64.0)return current;
    vec3 lo=current,hi=current;
    const ivec2 steps[4]=ivec2[4](ivec2(-1,0),ivec2(1,0),ivec2(0,-1),ivec2(0,1));
    // Reuse the normal reconstruction samples. A moving foreground edge
    // must not widen the permitted history range of the background.
    float limit=max(0.7,pos.z*0.006);
    for(int i=0;i<4;i++) {
        if(abs(depthDelta[i])>limit)continue;
        vec3 c=texelFetch(scene,clamp(p+steps[i],ivec2(0),size-1),0).rgb;
        lo=min(lo,c);hi=max(hi,c);
    }
    float contrast=luminance(hi-lo);
    if(contrast<0.026)return current;
    vec2 f=fract(old);
    float coverage=0.0;
    vec3 sum=vec3(0);
    for(int i=0;i<4;i++) {
        ivec2 offset=ivec2(i&1,i>>1);
        ivec2 q=ivec2(old)+offset;
        float d=texelFetch(oldDepth,q,0).r;
        float oldZ=-rt.prevDown.w/max(-rt.prevRight.w-d,1e-6);
        if(d>=1.0 || abs(oldZ-z)>max(0.7,z*0.006))continue;
        vec2 weights=mix(1.0-f,f,vec2(offset));
        float w=weights.x*weights.y;
        sum+=w*texelFetch(oldScene,q,0).rgb;
        coverage+=w;
    }
    if(coverage<0.55)return current;
    vec3 history=sum/coverage;
    vec3 delta=abs(history-current);
    float reactive=1.0-smoothstep(0.045,0.22,max(delta.r,max(delta.g,delta.b)));
    float weight=0.44*rt.prevForward.w*coverage*reactive*smoothstep(0.026,0.12,contrast)
        *smoothstep(0.015,0.3,movement)*(1.0-smoothstep(20.0,64.0,movement));
    return mix(current,clamp(history,lo,hi),weight);
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    ivec2 extent = textureSize(depthImage, 0);
    float center = depthAt(p, extent);
    vec2 size=vec2(extent), uv=gl_FragCoord.xy/size;
    int settings=int(worldUp.w);
    float finish=float((settings>>8)&255)/255.0;
    float sky=float((settings>>16)&255)/255.0;
    float wet=float(int(worldUp.w)&255)/255.0;
    bool temporalDebug=rt.controls.w>0.5 && rt.controls.x==5.0;
    vec3 source=resolveEdge(uv,1.0/size,texelFetch(scene,p,0).rgb,finish);
    if (center < 4.0 || texelFetch(depthImage,p,0).r>=1.0 || center>65536.0) {
        out_color = vec4(temporalDebug ? vec3(0.18*luminance(source)) : finishColor(source,finish),1.0);
        return;
    }
    // Use the nearest continuous side of each depth gradient at silhouettes.
    vec3 a = relativePoint(p, ivec2(1,0), extent, center);
    vec3 b = relativePoint(p, ivec2(-1,0), extent, center);
    vec3 c = relativePoint(p, ivec2(0,1), extent, center);
    vec3 d = relativePoint(p, ivec2(0,-1), extent, center);
    vec3 n = cross(abs(a.z) < abs(b.z) ? a : -b, abs(c.z) < abs(d.z) ? c : -d);
    n *= -inversesqrt(max(dot(n,n), 1e-16));

    float radius = 30.0;
    float pixels = clamp(radius * projection.z / center, 2.0, 64.0);
    float occlusion = 0.0;
    // A fixed disk keeps the pattern stable in motion without temporal history.
    vec2 dir = vec2(1,0);
    if (projection.w > 0.0 && center<2600.0) for (int i = 0; i < 16; ++i) {
        float t = (float(i)+1.0) / 16.0;
        ivec2 offset = ivec2(round(dir * (1.0 + t*t*pixels)));
        vec3 delta = relativePoint(p, offset, extent, center);
        float dist2 = max(dot(delta, delta), 0.0001);
        float horizon = max(0.0, (dot(n,delta) - 0.12) * inversesqrt(dist2) - 0.085);
        occlusion += horizon * max(0.0, 1.0 - dist2/(radius*radius));
        dir = mat2(-0.737369,0.675490,-0.675490,-0.737369) * dir;
    }
    float strength = projection.w * (1.0 - smoothstep(1500.0,2600.0,center));
    float visibility = 1.0 - min(0.54, strength * occlusion * (2.65/16.0));
    if(keyLight.w>0.0) visibility *= 1.0 - 0.40 * keyLight.w * contact(p,extent,center,n,keyLight.xyz,24.0);
    vec3 pos=vec3((gl_FragCoord.xy-0.5*size)/projection.z,1.0)*center;
    vec3 ray=normalize(pos);
    float up=dot(n,worldUp.xyz);
    int packedLight=int(sun.w);
    float haze=float(packedLight&63)/63.0;
    vec3 probe=vec3((packedLight>>6)&63,(packedLight>>12)&63,(packedLight>>18)&63)/63.0;
    float daylight=sky*0.68;
    vec3 beforeHistory=source;
    if(rt.prevForward.w>0.0)source=stableEdge(source,pos,p,extent,vec4(b.z,a.z,d.z,c.z));
    if(temporalDebug) {
        // Original unfiltered history remains intact. Mark the change due
        // solely to reprojection before atmospheric lighting and the HUD.
        vec3 delta=abs(source-beforeHistory);
        float codes=255.0*max(delta.r,max(delta.g,delta.b));
        vec3 debugColor=vec3(0.18*luminance(beforeHistory));
        if(codes>=1.0) debugColor=vec3(0.0,0.65,0.65);
        if(codes>=4.0) debugColor=vec3(0.8,0.0,0.8);
        out_color=vec4(debugColor,1.0);
        return;
    }
    vec3 color=transport(source*visibility,pos,n);
    if(haze>0.0) {
        vec3 solar=sun.xyz*inversesqrt(max(dot(sun.xyz,sun.xyz),1e-6));
        vec3 scatter=vec3(0);
        for(int i=0;i<6;i++) {
            vec2 v=clamp(uv+vec2(0.035*(float(i)-2.5),-0.09-0.05*float(i)),vec2(0.002),vec2(0.998));
            float z=depthAt(ivec2(v*size),extent);
            vec3 incoming=sampleScene(v);
            daylight+=smoothstep(600.0,2400.0,z)*smoothstep(0.16,0.55,luminance(incoming))*0.053;
            scatter+=min(incoming,vec3(0.65))*(1.0-smoothstep(40.0,400.0,abs(z-center)));
        }
        if(rt.eyeSun.w==0.0 && daylight>0.02 && dot(solar,worldUp.xyz)>0.0) {
            float shade=contact(p,extent,center,n,solar,84.0);
            color*=1.0+haze*daylight*(0.14*max(0.0,dot(n,solar))-0.46*shade);
        }
        // Low-frequency bounce stays bounded around emissive surfaces.
        vec3 diffuse=clamp(scatter/6.0,0.0,0.5);
        vec3 chroma=diffuse-vec3(luminance(diffuse));
        float indirect=(0.45+0.55*visibility)*(1.0-smoothstep(0.14,0.64,luminance(source)));
        if(rt.rightGI.w==0.0)color+=haze*indirect*sqrt(max(source,vec3(0.0)))*max(vec3(0),diffuse+chroma*0.6)*0.32;
        float horizon=1.0-clamp(abs(dot(ray,worldUp.xyz)),0.0,1.0);
        float fog=1.0-exp(-max(center-260.0,0.0)*0.000085);
        vec3 air=mix(vec3(0.27,0.31,0.37),vec3(0.63,0.70,0.77),daylight);
        fog=1.0-(1.0-fog)*exp(-sky*horizon*horizon*max(0.0,center-95.0)*0.00027);
        color=mix(color,air,fog*haze);
        if(rt.controls.w>0.5 && rt.forwardAxis.w>0.0 && rt.downAxis.w>0.0) {
            vec3 shafts=lampMist(pos);
            color+=clamp(1.0-color,0.0,1.0)*(1.0-exp(-0.74*haze*shafts));
        }
        if(rt.controls.w>0.5 && rt.controls.y>0.0 && rt.eyeSun.w>0.0) {
            color=sunMist(color,pos,haze*rt.controls.y*rt.eyeSun.w);
        } else if(solar.z>0.12) {
            vec2 target=0.5+solar.xy*projection.z/(solar.z*size);
            float energy=0.0;
            for(int i=1;i<=10;i++) {
                vec2 t=mix(uv,target,0.06*float(i));
                if(any(lessThan(t,vec2(0)))||any(greaterThan(t,vec2(1)))) break;
                energy+=smoothstep(800.0,2500.0,depthAt(ivec2(t*size),extent))*
                        smoothstep(0.3,0.9,luminance(sampleScene(t)));
            }
            color+=vec3(1.0,0.88,0.65)*energy*(0.006+0.015*sky)*haze*pow(max(dot(ray,solar),0.0),5.0);
        }
    }
    float waterZ=0.0;
    if(rt.controls.w>0.5 && rt.lightU.w>0.0)waterZ=waterDistance(uv);
    bool inWater=waterZ>0.0 && waterZ+0.75<center;
    if(inWater)color=waterColumn(color,uv,extent,center,waterZ,wet,sky,probe);
    if(!inWater && wet>0.0 && up>0.82 && center<900.0) {
        vec4 hit=reflection(pos,n,extent);
        float fresnel=pow(1.0-clamp(-dot(ray,n),0.0,1.0),4.0);
        // Reduce reflections on irregular and matte surfaces. Sample neighboring
        // colors explicitly so silhouettes do not use divergent derivatives.
        vec2 shift=vec2(2.0,1.0)/size;
        vec3 local=0.5*(sampleScene(clamp(uv+shift,vec2(0),vec2(1)))+
                        sampleScene(clamp(uv-shift,vec2(0),vec2(1))));
        float grain=length(local-source)/max(0.15,luminance(source));
        float gloss=1.0-0.8*smoothstep(0.06,0.52,grain);
        float amount=wet*smoothstep(0.82,0.99,up)*gloss*(0.085+0.39*fresnel)*(1.0-smoothstep(500.0,900.0,center));
        // Lift coherent lamp reflections, leaving rough texture, silhouettes
        // and missing rays on the original environment estimate.
        float optics = rt.controls.w>0.5 ? rt.controls.z : 0.0;
        float coherentWeight = 1.0-smoothstep(0.08,0.35,grain);
        // Bright fixtures should be legible without amplifying dark room
        // reflections on top of the floor's existing baked occlusion.
        float brighter = smoothstep(0.0,0.12,luminance(hit.rgb-color));
        amount *= 1.0+optics*coherentWeight*hit.a*brighter*(0.32+0.18*fresnel);
        vec3 fallback=mix(color, mix(probe,vec3(0.40,0.46,0.55),daylight),0.17+0.21*fresnel);
        color=mix(color,mix(fallback,hit.rgb,hit.a),amount);
    }
    out_color=vec4(finishColor(color,finish),1.0);
}
