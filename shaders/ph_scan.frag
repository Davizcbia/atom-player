#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: a sculpture of cloud as it was measured (tools/phoenixfit/scan.py): how high every place of it stands, how thick it is, and how far the two lamps
// reach, in a coarse grid. No picture and no colour is kept: what is seen here is worked out from the shape. A ray walks down onto the relief, so near ones show their depth.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
#include "ph_pose.glsl"
layout(std140, binding = 2) uniform C { vec4 at; vec4 how; vec4 place; vec4 deep; vec4 look; vec4 cool; vec4 warm; vec4 rim; vec4 warm2; } s;
// at: where (camera's axes), size | how: how much, turned, tipped, sculpture index | place: its point that lies there (across, down), how high it is, how wide to that | deep: lowest, highest, a texel's size, how many of the picture's pixels a texel is
// look: how soft it is seen through, how much it drifts, fine grain close by, breath round it | cool, warm: towards the lamps, how strong | rim: what is thin shines, warm one, how blue the cool light is | look.x, warm2.z, rim.w: where the camera stood that measured it | warm2.x: how much of the sky it covers, w: out of focus
layout(binding = 3) uniform sampler2D scan;  // height, how much of the cool lamp it gets, thickness, how much of the warm one (Phoenix::readScans works both out from the shape)
layout(binding = 4) uniform sampler2D lamps; // where it is so thin that both come through it
layout(binding = 5) uniform sampler3D noise;
// How each lamp looks on it, by how much of it there is: measured, and straight up to 1; the dark parts are bluer, what is brighter than 1 turns white.
vec3 coolOf(float x) { float y = min(x, 1.), more = smoothstep(1., 2., x); vec3 a = vec3(.105 * pow(y, 1.6), .520 * y, .880 * pow(y, .84)), b = vec3(.040 * pow(y, 1.5), .400 * pow(y, 1.06), 1.02 * pow(y, .84)); return mix(mix(a, b, s.rim.z), vec3(.24, .92, 1.24), more); }
vec3 warmOf(float x) { float y = min(x, 1.), more = smoothstep(1., 2., x); return mix(vec3(.86 * y, .300 * pow(y, 1.12), .130 * pow(y, 1.05)), vec3(1.10, .74, .62), more); }
vec3 toOwn(vec3 v) { float c = cos(s.how.y), n = sin(s.how.y), c2 = cos(s.how.z), n2 = sin(s.how.z); v.z = -v.z; v = vec3(v.x * c - v.z * n, v.y, v.z * c + v.x * n); return vec3(v.x, v.y * c2 + v.z * n2, v.z * c2 - v.y * n2); }
// It was measured along the rays of the camera that saw it (which stood at `from`, in its own lengths): from there every height lies exactly where it was seen, from elsewhere they part.
vec2 spot(vec3 p) { vec3 from = vec3(s.look.x, s.warm2.z, s.rim.w); p = from + (p - from) * (from.z / max(from.z - p.z, .02)); return vec2(s.place.x + p.x / (s.place.z * s.place.w), s.place.y - p.y / s.place.z); }
vec2 inside(vec2 q) { vec2 e = min(q, 1. - q); return vec2(min(e.x, e.y), 0.); }
float bump3(vec3 p) { return textureLod(noise, p, 0.).a * .6 + textureLod(noise, p * 2.13 + .31, 0.).a * .4; }
vec4 soft(vec2 q, float l) { vec2 d = exp2(l) / vec2(textureSize(scan, 0)) * .75; vec4 v = textureLod(scan, q, l) * .25; for (int i = 0; i < 6; i++) { float a = float(i) * 1.0472 + .5; v += textureLod(scan, q + vec2(cos(a), sin(a)) * d, l) * .125; } return v; } // the smaller sizes, without their squares
// The back and turned-under hem are a closed volume behind the surveyed
// front. Folds are in object space, including the part hidden at 197 s.
float mantle(vec3 p) {
    vec3 a = (p-vec3(-.045+.185*p.y,-.046,-.73))/vec3(.299,.393,.428);
    a.x *= 1.+.45*p.y;
    a.y += .045*sin(17.*p.z+4.*p.x);
    float u = p.z - .42*p.y + .022*sin(14.*p.y+3.*p.z);
    float folds = .054*sin(53.*u)+.026*sin(94.*u+1.6)+.080*sin(23.*u);
    folds += .032*sin(47.*p.y+13.*p.z+sin(21.*p.z));
    return dot(a,a)-1.+folds;
}
vec3 amber(float b) {
    return vec3(.96,.33,.068)*min(1.,b) + vec3(.28,.27,.115)*max(0.,b-1.);
}
// Turbulence advects only the thin gas. Lock the dense core to the sculpture.
// The channels use the same repeatable 64^3 field as the other clouds.
vec4 vapour(vec3 p) {
    float age=u.a.w-197.;
    vec3 a=p*vec3(.145,.113,.15)-vec3(.0009,.0016,.0004)*age;
    vec4 curl=textureLod(noise,a+.31,0.)-.5;
    vec3 b=a*2.07+.036*curl.xyz;
    vec4 mid=textureLod(noise,b,0.)-.5;
    vec4 small=textureLod(noise,b*2.23+.041*mid.yzx,0.)-.5;
    return curl+.61*mid+.35*small+.19*(textureLod(noise,b*5.2+.08*small.xyz,0.)-.5);
}
// Integrate the sparse outer envelope up to the opaque part of the ray.
// Red and blue are separate optical depths for the two illuminated regions.
vec3 veil(vec3 ro, vec3 rd, float start, float stop) {
    vec3 fog=vec3(0.);
    float ds=(stop-start)/24.;
    for(int i=0;i<24;i++) {
        vec3 p=ro+rd*(start+ds*(float(i)+.5));
        float shell=s.how.w==3.?mantle(p):2.;
        if(s.how.w==3. && p.z<-.39 && shell>.9) continue;
        vec2 q=spot(p);
        vec4 m=textureLod(scan,clamp(q,.0,1.),5.6);
        float mask=smoothstep(-.032,.025,inside(q).x);
        float surf=mask*m.z*(1.-smoothstep(.0,.148,abs(p.z-m.x)));
        float side=1.-smoothstep(-.13,.19,shell);
        if(max(surf,side)<.002) continue;
        vec4 w=vapour(p);
        float rho=smoothstep(-.18,.47,w.x+.37*w.y);
        float gold=(s.how.w==3.?1.-smoothstep(.285,.39,q.x):1.)*smoothstep(.02,.22,m.w);
        float blue=smoothstep(.035,.49,m.y);
        vec3 reach=vec3(surf*gold+side,surf*blue,surf*.36+side*.28);
        fog+=reach*(.047+1.49*rho*rho)*ds;
    }
    return 1.-exp(-fog*vec3(4.1,5.8,3.2));
}
void hood(vec3 ro, vec3 rd) {
    float start=max(.001,(s.deep.y+.001-ro.z)/rd.z), end=(-1.34-ro.z)/rd.z;
    if(end<=start) return;
    vec3 first=ro+rd*start, last=ro+rd*end;
    if(min(first.x,last.x)>.65 || max(first.x,last.x)<-.64 ||
       min(first.y,last.y)>.63 || max(first.y,last.y)<-.63) return;
    // Find the first boundary of the union. Refine in depth, with no
    // screen-space jitter or time-dependent UV offsets on the face.
    float l=start, h=start;
    bool front=false, found=false;
    for(int i=0;i<=96;i++){
        h=mix(start,end,float(i)/96.);
        vec3 p=ro+rd*h;
        vec2 q=spot(p);
        if(p.z>=s.deep.x && inside(q).x>0.){
            vec4 m=textureLod(scan,q,0.);
            front=m.z>.36 && p.z<=m.x;
        }
        if(front || mantle(p)<0.) {found=true; break;}
        l=h;
    }
    vec3 gas=veil(ro,rd,max(.001,start-.17),found?h:end);
    vec3 emission=gas.x*vec3(.89,.32,.12)+gas.y*vec3(.062,.39,1.09)+gas.z*vec3(.07,.029,.17);
    if(!found) {o=vec4(emission,gas.z)*s.how.x; return;}
    for(int i=0;i<8;i++){
        float t=.5*(l+h); vec3 p=ro+rd*t;
        vec2 q=spot(p); vec4 m=textureLod(scan,q,0.);
        if(front ? (inside(q).x>0. && m.z>.36 && p.z<=m.x) : mantle(p)<0.) h=t;
        else l=t;
    }
    vec3 p=ro+rd*h;
    vec3 light=normalize(s.warm.xyz), sky=normalize(s.cool.xyz);
    float grain=bump3(p*14.)+.48*bump3(p*43.)-.74;
    vec4 cloud=vapour(p);
    float density=cloud.x+.42*cloud.y;
    float tendril=exp(-abs(density-.08)*16.);
    vec3 col; float alpha=1., core=0.;
    if(front){
        vec2 q=spot(p);
        float lod=max(0.,-log2(s.deep.w));
        vec4 m=textureLod(scan,q,lod);
        vec2 e=vec2(.004,0.);
        vec3 n=normalize(vec3(textureLod(scan,q-e,2.).x-textureLod(scan,q+e,2.).x,
                              textureLod(scan,q+e.yx,2.).x-textureLod(scan,q-e.yx,2.).x,.008));
        float face=smoothstep(.36,.46,q.x)*(1.-smoothstep(.70,.78,q.x))*smoothstep(.18,.3,q.y)*(1.-smoothstep(.59,.69,q.y));
        core=face;
        float fill=max(0.,dot(n,sky));
        float a=m.y*1.46+face*(.016+.235*fill*fill);
        vec2 eye=(q-vec2(.493,.345))/vec2(.066,.030);
        eye.y-=.45*eye.x;
        a*=1.-.57*exp(-dot(eye,eye));
        float cheek=smoothstep(.47,.64,q.x);
        a*=1.-face*(1.-cheek)*.29;
        float b=m.w*1.18;
        float fabric=(1.-smoothstep(.29,.37,q.x))*(1.-smoothstep(.58,.75,q.y));
        b=mix(b,min(b,1.45)*(.58+.78*max(0.,dot(n,light))+.67*grain),fabric);
        col=coolOf(a)+mix(warmOf(b),amber(b),fabric)+vec3(.012,.010,.042);
        col+=vec3(.96,.86,.81)*textureLod(lamps,q,max(0.,lod-1.)).r;
        // A shallow grazing ray can enter through the hem first.
        float backed=(1.-smoothstep(.40,.47,q.x))*smoothstep(.09,.17,q.y);
        float hem=backed*(1.-smoothstep(.17,.29,q.x))*(1.-smoothstep(.64,.73,q.y));
        float side=max(1.-smoothstep(.39,.84,m.z),smoothstep(.002,.026,m.x-p.z));
        col=mix(col,amber(1.33+.47*grain+.25*sin(43.*p.z-21.*p.y)),hem*side);
        alpha=mix(smoothstep(.36,.88,m.z),1.,backed);
        float rim=textureLod(lamps,q,max(lod,2.)).r;
        col+=vec3(1.35,1.42,2.10)*rim;
        float plume=smoothstep(.63,.80,q.x)*(1.-smoothstep(.16,.31,q.y));
        // A spray of curved filaments follows the plume in scan space.
        float along=clamp((q.x-.664)/.265,0.,1.);
        float strand=(q.y-.173+.105*sin(1.86*along)+.008*cloud.w)/(.31+along);
        float threads=pow(.5+.5*cos(357.*strand+3.*cloud.z),5.);
        float spray=exp(-strand*strand*268.);
        col+=plume*vec3(.11,.81,1.10)*(.15+.17*cloud.z+spray*(.7+2.65*threads));
        float crease=.55*exp(-abs(q.x-.337-.085*(q.y-.4)-.009*sin(12.*q.y))*168.);
        col+=vec3(1.5,1.12,1.3)*crease*smoothstep(.11,.22,q.y)*(1.-smoothstep(.45,.68,q.y));
        float base=smoothstep(.59,.83,q.y);
        alpha*=mix(.85+.12*smoothstep(-.35,.23,density),.58+.39*smoothstep(-.26,.18,density),base);
        alpha*=mix(1.,.66+.29*smoothstep(-.22,.13,cloud.w),plume);
        col*=max(.12,1.+base*(1.22*density+.45*cloud.w));
        col+=base*vec3(.065,.29,.58)*tendril*max(0.,cloud.w+.12);
    }else{
        vec3 e=vec3(.002,0.,0.);
        vec3 n=normalize(vec3(mantle(p+e)-mantle(p-e),mantle(p+e.yxy)-mantle(p-e.yxy),mantle(p+e.yyx)-mantle(p-e.yyx)));
        col=amber(.25+1.35*max(0.,dot(n,light))+.62*grain)+coolOf(.66*max(0.,dot(n,sky)));
    }
    float porous=1.-core*.74;
    float billow=clamp(.93+porous*(.74*density+.39*cloud.z+.15*tendril)+.17*grain,.34,1.62);
    float hot=smoothstep(.26,.84,col.r);
    col*=mix(vec3(.90,.90,1.21),vec3(1.24,1.45,.84),hot);
    // Dense knots absorb background starlight. Only the diffuse material
    // around them scatters it. Keep fine structure in the brow and cheek.
    float knot=smoothstep(.54,.99,alpha);
    alpha=mix(alpha,.986,knot*.85);
    alpha=mix(alpha,.976,.37*smoothstep(.24,.61,alpha));
    vec3 frost=textureLod(noise,p*1.86+.015*cloud.xyz,0.).xyz-.5;
    col+=core*vec3(.012,.043,.087)*max(0.,.26+density+.45*frost.x)*smoothstep(.035,.22,col.b)*exp(-80.*abs(spot(p).y-.415));
    col*=1.+.18*core*(cloud.y+.54*frost.z);
    vec3 scattered=emission*mix(.82,.23,core);
    // Grazing sunlight through the folded mantle.
    float flame=smoothstep(.25,.68,col.r);
    float fold=clamp(.68+.38*cloud.y+.27*cloud.w,.24,1.12);
    col*=mix(1.,fold,flame*.44);
    o=vec4(col*billow*alpha+scattered,alpha+gas.z*(1.-alpha))*s.how.x;
}

// A ray crosses the finite shells of the branches, stone, wings and figures.
// q is always the original measurement projection, not the current view.
float depthAt(vec2 q, int id) {
    float wide=textureLod(scan,q,5.).z;
    float radius=mix(.012,.089,smoothstep(.25,1.,wide));
    // Thick continuous stone below the raised ring. In grazing views
    // a shallow shell would let a ray step through the bevel.
    if(id==1 && q.x<.296 && q.y<.57) radius=mix(.077,.12,wide);
    if(id==5) radius*=.61;
    return radius;
}
// Sparse points belong to the cloud, hence no screen-space swimming.
vec3 motes(vec3 ro,vec3 rd,int id) {
    vec3 glow=vec3(0.);
    for(int j=0;j<3;j++) {
        float depth=.055-.101*float(j);
        float t=(depth-ro.z)/rd.z;
        if(t<=.02) continue;
        vec2 q=spot(ro+rd*t);
        if(inside(q).x<-.04 || q.y>.69) continue;
        float f=textureLod(scan,q,6.).z;
        float mask=smoothstep(.001,.094,f)*(1.-smoothstep(.54,.98,f));
        float scale=22.+9.*float(j);
        vec2 z=q*vec2(s.place.w,1.)*scale+float(j)*.46;
        vec2 cell=floor(z);
        float seed=h21(cell+float(j)*8.5);
        vec2 pt=fract(z)-.17-.66*vec2(h21(cell+.87),h21(cell+3.14));
        float dist=dot(pt,pt);
        float size=.038+.044*seed;
        float power=(.67+.32*sin(seed*37.+u.a.w*2.1))*mask*smoothstep(.58,.90,seed);
        glow+=power*(vec3(.28,1.21,1.89)*exp(-dist/(size*size))*2.6+
                     vec3(.02,.19,.69)*exp(-dist/(size*size*9.)));
    }
    return glow;
}
// Lit gas behind the roots and across the sill. Integrate separate lobes
// in world space so they outlast their nearer silhouettes.
vec4 cloudBank(vec3 ro,vec3 rd,int id) {
    bool tree=id==0;
    vec3 centre=tree?vec3(.183,-.350,-.439):vec3(-.545,-.156,-.483);
    vec3 radii=tree?vec3(.199,.146,.218):vec3(.169,.092,.164);
    vec3 a=(ro-centre)/radii,b=rd/radii;
    float det=dot(a,b)*dot(a,b)-dot(b,b)*(dot(a,a)-1.);
    if(det<=0.) return vec4(0.);
    float begin=max(.001,(-dot(a,b)-sqrt(det))/dot(b,b)),end=(-dot(a,b)+sqrt(det))/dot(b,b);
    if(begin>=end) return vec4(0.);
    vec4 accum=vec4(0.);
    for(int i=0;i<16;i++) {
        vec3 p=ro+rd*mix(begin,end,(float(i)+.5)/16.);
        vec3 v=(p-centre)/radii;
        vec4 w=vapour(p);
        float d=smoothstep(.0,.68,.72-dot(v,v)+.85*w.y+.21*w.z);
        float alpha=1.-exp(-d*(end-begin)*1.16);
        vec3 col=mix(vec3(.012,.035,.14),tree?vec3(.035,.16,.64):vec3(.87,2.16,2.44),
                     smoothstep(-.17,.97,v.y+1.46*w.x+.41*w.w));
        accum+=vec4(col,1.)*(1.-accum.a)*alpha;
    }
    return accum;
}
void volume(vec3 ro,vec3 rd,int id) {
    vec4 bank=id<2?cloudBank(ro,rd,id):vec4(0.);
    if(id==0 || id==2) bank.rgb+=motes(ro,rd,id)*(id==0?1.67:.23);
    o=bank*s.how.x;
    float lo=max(.002,(s.deep.y+.006-ro.z)/rd.z), hi=(s.deep.x-.098-ro.z)/rd.z;
    if(hi<=lo) return;
    vec2 u0=spot(ro+rd*lo),u1=spot(ro+rd*hi);
    if(any(greaterThan(min(u0,u1),vec2(1.08)))||any(lessThan(max(u0,u1),vec2(-.08)))) return;
    float l=lo,h=lo;
    bool hit=false;
    int steps=id==1?128:60;
    for(int i=0;i<=steps;i++) {
        h=mix(lo,hi,float(i)/float(steps));
        vec3 p=ro+rd*h;
        vec2 q=spot(p);
        if(inside(q).x>0.){
            vec4 m=textureLod(scan,q,0.);
            if(m.z>.16 && p.z<=m.x && m.x-p.z<depthAt(q,id)){hit=true;break;}
        }
        l=h;
    }
    if(!hit) return;
    for(int i=0;i<7;i++) {
        float t=(l+h)*.5;
        vec3 p=ro+rd*t;
        vec2 q=spot(p);
        vec4 m=textureLod(scan,q,0.);
        if(inside(q).x>0. && m.z>.16 && p.z<=m.x && m.x-p.z<depthAt(q,id)) h=t;
        else l=t;
    }
    vec3 p=ro+rd*h;
    vec2 q=spot(p);
    float lod=max(0.,-log2(s.deep.w));
    vec4 m=textureLod(scan,q,lod);
    vec4 mist=vapour(p);
    float skin=smoothstep(.003,.027,m.x-p.z);
    float rim=1.-smoothstep(.44,.997,textureLod(scan,q,4.4).z);
    float thin=textureLod(lamps,q,max(0.,lod-1.)).r;
    vec2 e=vec2(.005,0.);
    vec3 n=normalize(vec3(textureLod(scan,q-e,2.).x-textureLod(scan,q+e,2.).x,
                          textureLod(scan,q+e.yx,2.).x-textureLod(scan,q-e.yx,2.).x,.010));
    float cool=max(dot(n,normalize(s.cool.xyz)),0.);
    float warm=max(dot(n,normalize(s.warm.xyz)),0.);
    float a=m.y*s.cool.w*(.84+.36*cool),b=m.w*s.warm.w*(.84+.36*warm);
    float opacity=mix(smoothstep(.14,.89,m.z),.76,skin);
    vec3 blue=vec3(.057,.49,1.28),gold=vec3(1.,.345,.115);
    vec3 c=coolOf(a)+warmOf(b)+thin*vec3(1.5,1.54,1.7)+vec3(.006,.01,.034);
    if(id==0) {
        float crown=1.-smoothstep(.49,.61,q.y);
        float sun=smoothstep(.56,.74,q.x);
        vec3 edge=mix(vec3(.035,.38,1.37),gold,sun);
        float broken=smoothstep(-.29,.34,mist.x+.36*mist.w);
        c=mix(c*vec3(.67,1.,1.26)+blue*(.08+.27*rim),
              c*(.032+.57*rim)+edge*(rim*(.69+broken)+.56*sun*broken*warm+.54*cool*broken*(1.-sun)*(1.-smoothstep(.24,.36,q.y))),crown);
        c+=edge*thin;
        float split=abs(q.x-.653+.22*(q.y-.29)+.049*mist.x+.026*sin(q.y*38.+mist.y));
        c+=gold*crown*exp(-split*79.)*smoothstep(.09,.21,q.y)*(.13+1.52*broken*broken);
        c+=blue*(1.-crown)*smoothstep(.41,.85,cool)*(.45+.37*mist.z);
        vec2 orb=(q-vec2(.392,.424))*vec2(s.place.w,1.);
        c+=vec3(.32,1.44,2.)*exp(-dot(orb,orb)*4050.);
        c*=mix(1.,.78+.41*mist.y,crown);
    } else if(id==1) {
        bool left=q.x<.30;
        vec2 d=q-(left?vec2(.18,.363):vec2(.697,.455));
        d.y-=(left?-.045:.12)*d.x;
        float r=length(d/(left?vec2(.072,.081):vec2(.058,.081)));
        vec2 axis=d/(left?vec2(.072,.081):vec2(.058,.081));
        float theta=atan(axis.y,axis.x+.00001);
        r+=.044*sin(theta*7.+.4)+.028*sin(theta*13.);
        float jamb=1.-smoothstep(.43,.48,q.y-.14*(q.x-.18));
        jamb*=left?1.-smoothstep(.25,.305,q.x):smoothstep(.59,.639,q.x)*(1.-smoothstep(.77,.84,q.x));
        float annulus=1.-smoothstep(.14,.243,abs(r-1.+.045*mist.y));
        float flare=smoothstep(.34,1.27,s.deep.w);
        float seam=exp(-abs(q.x-(left?.097:.626))*95.);
        float bevel=exp(-abs(r-1.165)*32.);
        vec3 panel=vec3(.074,.36,.63)*(.44+.89*mist.x)+vec3(.82,1.49,1.84)*(rim+thin+.21*cool+.14*flare)+c*.39;
        panel=mix(panel,vec3(.006,.022,.053)+vec3(.16,.73,.69)*pow(cool,5.)+.21*gold*warm,annulus);
        panel+=vec3(1.9,1.61,1.24)*seam*(.88+flare*1.94)+vec3(.36,1.35,1.23)*bevel*(.45+flare);
        panel*=1.-.71*annulus;
        panel+=vec3(.35,.74,.69)*exp(-abs(r-.823)*33.);
        c=mix(c,panel,jamb);
        c+=vec3(.39,.95,1.07)*rim*flare*step(.15,q.y)*step(q.x,.3);
        opacity=mix(opacity,max(opacity,.75),skin)*mix(1.,.46+.54*annulus,jamb);
        c*=1.-.64*annulus*jamb;
        c+=jamb*annulus*vec3(.14,.8,.63)*smoothstep(.36,.80,warm);
        // Fine, broken scattering along the two bevels.
        c+=jamb*vec3(.48,1.28,1.21)*exp(-abs(r-1.22+.035*mist.x)*34.)*
           smoothstep(-.19,.42,mist.w+.45*sin(theta*6.));
        c+=jamb*seam*vec3(1.9,.62,.17)*smoothstep(-.24,.36,mist.x);
        float facet=smoothstep(-.4,.62,cos(theta*2.-.65)+mist.y);
        c=mix(c,vec3(.005,.033,.083)+vec3(.04,.77,.79)*(.07+.94*facet)*(.31+cool+mist.x*.4),jamb*annulus*.86);
        c+=jamb*(vec3(.26,1.23,1.17)*exp(-abs(r-.805)*27.)*(.33+facet)+gold*seam*(.68+mist.w));
        c*=1.-jamb*(1.-annulus)*(.26+.38*mist.x);
        c+=jamb*(1.-annulus)*vec3(.13,.48,.91)*smoothstep(.10,.53,mist.z);
        c+=jamb*vec3(.16,.64,.89)*exp(-abs(r-1.25)*10.)*(.58+.52*mist.y);
    } else if(id==2) {
        float wing=smoothstep(.605,.735,q.x)*(1.-smoothstep(.37,.57,q.y));
        c*=mix(.69,1.07,smoothstep(.11,.64,c.b));
        c=mix(c*vec3(.78,.83,.89),c*.46+vec3(.056,.52,1.01)*(.085+cool*.60+thin*4.7),wing);
        c*=mix(.71,1.1,smoothstep(.12,.44,max(c.b,c.r)));
        c+=blue*(.44*rim+.53*thin);
        c*=1.+wing*(.62*mist.x+.30*mist.w);
        c+=wing*vec3(.052,.39,.52)*smoothstep(.02,.14,thin);
        c*=1.-.32*wing*(1.-smoothstep(.02,.085,thin));
        c*=.64+.48*smoothstep(.22,.76,c.b);
        c+=gold*warm*.20*smoothstep(.35,.49,q.y);
        float quill=smoothstep(.042,.235,thin);
        float flight=smoothstep(.642,.734,q.x)*(1.-smoothstep(.38,.465,q.y));
        vec3 feather=vec3(.039,.67,.99)*(.047+.19*cool+quill*(.79+.66*mist.y)+.12*rim);
        feather*=.76+.39*smoothstep(-.28,.37,mist.w)+.17*mist.x;
        feather+=vec3(.08,.54,.73)*quill*pow(cool,3.);
        c=mix(c,feather,flight*.96);

        c+=vec3(.03,.32,.66)*rim*(1.-smoothstep(.26,.42,q.x));
        c+=vec3(.056,.45,.46)*wing*quill*.20;
        float cover=length((q-vec2(.712,.332))*vec2(11.,10.));
        c*=1.-.58*exp(-cover*cover)*(.85+.36*mist.y);
        c+=vec3(.08,.63,1.07)*smoothstep(.11,.52,mist.z)*exp(-cover*cover);
        c+=vec3(.026,.24,.61)*(1.-smoothstep(.235,.331,q.x))*smoothstep(-.28,.51,mist.y);
    } else if(id==4) {
        c*=vec3(1.03,1.14,1.35)*smoothstep(.08,.63,max(c.b,c.r));
        c+=vec3(.32,1.02,1.24)*pow(cool,5.)*.46;
        c+=vec3(.12,.84,1.34)*(rim*.88+thin*.65)*smoothstep(.01,.36,a)+.16*gold*warm;
    } else {
        float wing=smoothstep(.058,.14,abs(q.x-.5));
        c=mix(c,c*.63+vec3(.02,.135,.21)*cool,wing);
        float centre=1.-smoothstep(.04,.112,abs(q.x-.5));
        float sash=q.y+1.39*(q.x-.5)+.012*mist.y+5.6*(q.x-.5)*(q.x-.5);
        float flame=centre*smoothstep(.374,.482,sash)*(1.-smoothstep(.503,.591,sash));
        flame*=smoothstep(.32,.43,q.y)*(1.-smoothstep(.53,.61,q.y));
        c*=1.-.80*centre*smoothstep(.52,.67,q.y);
        c*=.52+.53*smoothstep(.08,.43,max(c.b,c.r))+.19*mist.y;
        float legs=centre*smoothstep(.51,.65,q.y);
        c*=1.-legs*.52;
        c+=vec3(.55,.19,.067)*pow(warm,2.)*legs;
        c+=vec3(.34,.108,.062)*legs*exp(-abs(q.x-.55+.012*mist.x)*93.);
        c+=vec3(.13,.51,.95)*legs*pow(max(0.,dot(n,vec3(-.78,.46,.4))),4.);
        c*=1.-.32*legs*smoothstep(.21,.65,warm)*smoothstep(.49,.51,q.x);
        c+=vec3(.16,.64,1.0)*max(cool-.2,0.)*centre*(1.-.74*legs);
        c+=vec3(.36,.16,.095)*smoothstep(.13,.31,thin);
        c+=vec3(.066,.53,1.15)*centre*exp(-abs(sash-.409)*36.)*(.5+.46*mist.x);
        c=mix(c,vec3(1.45,.229,.011)*(.63+.54*warm)+.10*c,flame*.97);
        c+=vec3(.16,.84,1.22)*rim*(1.-centre*.78)*(1.-.76*smoothstep(.27,.44,q.y));
        float body=centre*(1.-smoothstep(.50,.64,q.y));
        float sculpt=.16+.73*cool*cool+.42*warm;
        c*=1.-body*.48;
        c+=body*(blue*.31*cool+gold*.30*warm);
        c+=wing*vec3(.018,.092,.21)*(.48+.44*mist.x);
        for(int i=0;i<2;i++){
            vec2 face=q-(i==0?vec2(.494,.269):vec2(.520,.393));
            face.x*=i==0?1.:-1.;
            face.y+=.58*face.x;
            face/=vec2(.015,.042);
            float head=1.-smoothstep(.74,1.34,length(face));
            vec2 eye=(face-vec2(.39,-.14))*vec2(4.2,12.);
            vec2 mouth=(face-vec2(.69,.46))*vec2(3.8,14.);
            vec3 cheek=mix(vec3(.048,.34,.54),vec3(1.21,.43,.16),smoothstep(-.74,.42,face.x));
            cheek*=.18+.85*sculpt+.48*exp(-abs(face.x-.84)*7.);
            cheek*=1.-.64*exp(-dot(eye,eye))-.54*exp(-dot(mouth,mouth));
            vec2 brow=(face-vec2(.34,-.30))*vec2(2.9,9.);
            vec2 nose=(face-vec2(.73,.06))*vec2(6.4,3.8);
            cheek+=vec3(.34,.34,.23)*exp(-dot(brow,brow))+
                   vec3(.44,.23,.11)*exp(-dot(nose,nose));
            cheek*=.72+.22*smoothstep(.0,.6,face.x);
            c=mix(c,cheek,head);
        }
        float fold=q.y+1.53*(q.x-.5)+.008*mist.x;
        float torso=centre*smoothstep(.30,.38,q.y)*(1.-smoothstep(.58,.64,q.y));
        c*=1.-torso*(.63*exp(-abs(fold-.373)*38.)+.65*exp(-abs(fold-.556)*56.));
        c+=vec3(.19,.63,.97)*torso*exp(-abs(fold-.399)*80.);
        c+=vec3(1.,.117,.008)*flame*.58;
        float armShade=exp(-abs(q.x-.549+.13*(q.y-.458))*255.);
        c*=1.-.72*armShade*smoothstep(.37,.418,q.y)*(1.-smoothstep(.48,.515,q.y));
        c*=1.-.36*torso*exp(-abs(fold-.525)*42.);
        float calves=centre*smoothstep(.56,.665,q.y);
        c+=calves*vec3(.52,.226,.147)*smoothstep(.36,.81,warm);
        c*=1.-calves*.57*exp(-abs(q.x-.505)*97.);
    }
    // Sample the illuminated atmosphere up to the point of contact.
    vec3 gas=veil(ro,rd,max(.001,h-.15),h);
    vec3 light=vec3(.11,.34,.86)*gas.y+vec3(.74,.21,.09)*gas.x;
    light+=vec3(.11,.09,.28)*gas.z;
    float k=clamp(.99+.69*mist.x+.32*mist.y+.2*mist.w,.46,1.53);
    // Keep dark gas between highlights and preserve luminous edges.
    float energy=max(c.r,max(c.g,c.b));
    c*=mix(.56,1.17,smoothstep(.045,.64,energy));
    opacity*=.82+.175*smoothstep(-.46,.12,mist.z);
    o=(vec4(c*k*opacity+light*(id==0?.24:.42),opacity)+bank*(1.-opacity))*s.how.x;
}
void main() {
    vec2 px=(uv-.5)*u.a.xy*vec2(1,-1)/u.a.z+u.eye.zw;
    vec3 ro=toOwn(-s.at.xyz)/s.at.w,rd=toOwn(normalize(vec3(px/u.c.x,1.)));
    o=vec4(0);
    int id=int(s.how.w+.5);
    if(id==3) hood(ro,rd); else volume(ro,rd,id);
}
