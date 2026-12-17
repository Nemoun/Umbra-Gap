// Room G is the default. The generator supplies actual wall spans including shared-wall
// offsets, door heads and window sills. Units are metres, north is -Z.
module.exports = function galleryTrim(spans,style) {
    const lines=['# Umbra Gap | gallery joinery and stone inlays'];
    const vertices=new Map();
    const lo=[Infinity,Infinity,Infinity], hi=lo.map(x=>-x);
    const ink=12, enamel=16, edge=18, stone=7, brass=10, shade=14;
    for(let i=0;i<32;i++) lines.push('vt '+(i+.5)/32+' 0.5');
    function face(color,points) {
        const indices=points.map(p=>{
            p.forEach((v,k)=>{lo[k]=Math.min(lo[k],v);hi[k]=Math.max(hi[k],v);});
            const key=p.map(v=>+v.toFixed(5)).join(' ');
            if(!vertices.has(key)) {
                vertices.set(key,vertices.size+1);
                lines.push('v '+key);
            }
            return vertices.get(key)+'/'+(color+1);
        });
        lines.push('f '+indices.join(' '));
    }
    function wall(span) {
        const {axis,plane,inward,start,end,low,high,internal=false}=span;
        const flip=axis==='X' ? inward<0 : inward>0;
        const point=(u,y,d)=>axis==='X' ? [plane+d*inward,y,-u] : [u,y,-plane-d*inward];
        function quad(c,...points) {
            face(c,flip?points.reverse():points);
        }
        // Each moulding closes into the old wall skin. Its front arris is chamfered.
        function bar(c,a,b,y,z,d,lip=.009) {
            if(b-a<.029 || z-y<.029) return;
            if(a<start-1e-5 || b>end+1e-5 || y<low-1e-5 || z>high+1e-5 || d>.19)
                throw Error('Gallery trim escaped its supporting wall');
            const ring=(depth,t)=>[point(a+t,y+t,depth),point(b-t,y+t,depth),
                point(b-t,z-t,depth),point(a+t,z-t,depth)];
            let prior=ring(.001,0);
            for(const next of [ring(d-lip,0),ring(d,lip)]) {
                for(let i=0;i<4;i++) {
                    const j=(i+1)%4;
                    quad(c,prior[i],prior[j],next[j],next[i]);
                }
                prior=next;
            }
            quad(c,...prior);
        }
        if(style) return style.wall(span,{bar,quad,point});
        // Shared walls extend to the centreline. Trim ends at the visible
        // return, otherwise the last pilaster disappears into the corner.
        const a=axis==='X' && start===21 ? 21.15 :
            axis==='N' && start===12 && !internal ? 12.15 : start;
        const b=axis==='X' && end===38 ? 37.85 :
            axis==='N' && end===27 && plane<22 ? 26.85 : end;
        if(high>=4.25) {
            bar(shade,a,b,3.96,4.25,.082);
            bar(stone,a,b,3.93,4.025,.123,.019);
            bar(brass,a,b,4.05,4.095,.103);
            bar(ink,a,b,4.12,4.25,.178,.022);
        }
        if(low>0) {
            bar(enamel,a,b,low+.12,low+.235,.088);
            bar(brass,a,b,low+.22,low+.263,.092);
            return;
        }
        if(high>1 && b-a>1.35) {
            // A recessed line under the cornice catches light at eye level.
            bar(shade,a+.14,b-.14,3.705,3.768,.037);
        }
        const top=high<1 ? high-.095 : 1.13;
        if(internal) bar(enamel,a,b,0,top,.028);
        bar(ink,a,b,0,.16,.063,.012);
        bar(shade,a,b,.15,.204,.078);
        bar(edge,a,b,top-.107,top-.025,.073,.014);
        bar(brass,a,b,top-.04,top,.085);
        if(high>1) bar(shade,a,b,top,top+.072,.095,.014);
        const count=Math.max(1,Math.round((b-a)/1.48));
        for(let i=0;i<count;i++) {
            const left=a+.153+i*(b-a-.306)/count, right=a+.153+(i+1)*(b-a-.306)/count;
            if(right-left<.32) continue;
            // Recessed fields retain the lacquer material between raised stiles.
            bar(edge,left,right,.25,.307,.067);
            bar(edge,left,right,top-.20,top-.143,.067);
            for(const x of [left,right-.053]) bar(edge,x,x+.053,.307,top-.20,.067);
            bar(ink,left+.053,right-.053,top-.246,top-.20,.051);
            if(i>0 && high>1 && i%2===0) {
                const u=left-.025;
                bar(shade,u-.09,u+.09,1.20,3.93,.061);
                bar(stone,u-.123,u+.123,3.77,3.925,.092);
                bar(brass,u-.115,u+.115,1.21,1.255,.08);
            }
        }
        if(high>1 && b-a>.45) {
            for(const x of [a,b-.14]) {
                bar(enamel,x,x+.14,.2,3.93,.081);
                bar(stone,x,x+.14,1.17,1.26,.112);
                bar(stone,x,x+.14,3.72,3.93,.112);
                bar(brass,x+.045,x+.095,1.29,3.68,.093);
                const corner=(a===21.15 || a===12.15) && x===a ||
                    (b===26.85 || b===37.85) && x===b-.14;
                if(corner) {
                    const left=x===a ? a : b-.255;
                    bar(enamel,left,left+.255,.2,3.93,.121,.021);
                    bar(brass,left+.118,left+.167,1.31,3.64,.138);
                    bar(stone,left,left+.255,1.15,1.27,.156,.019);
                    bar(stone,left,left+.255,3.69,3.89,.16,.023);
                    bar(ink,left,left+.255,0,.25,.152,.023);
                }
            }
        }
    }
    for(const span of spans) wall(span);

    // Flush stone work. Only the top faces are visible, below the puzzle rails.
    const floor=(c,p,y=.004)=>face(c,p.map(([x,n])=>[x,y,-n]));
    function strip(c,x0,x1,n0,n1) {
        floor(c,[[x0,n0],[x1,n0],[x1,n1],[x0,n1]]);
    }
    function border(c,x0,x1,n0,n1,t) {
        strip(c,x0,x1,n0,n0+t);
        strip(c,x0,x1,n1-t,n1);
        strip(c,x0,x0+t,n0+t,n1-t);
        strip(c,x1-t,x1,n0+t,n1-t);
    }
    if(style) style.floor({floor,border,strip,face});
    else galleryFloor();
    function galleryFloor() {
        border(ink,12.35,26.67,21.34,35.5,.19);
        border(brass,12.59,26.43,21.58,35.26,.053);
        border(enamel,12.71,26.31,21.7,35.14,.081);
        const polar=(r,a)=>[21+r*Math.cos(a),24.31+r*Math.sin(a)];
        const step=Math.PI/24;
        function band(c,r,s) {
            for(let i=0;i<48;i++) {
                const a=i*step,b=(i+1)*step;
                floor(c,[polar(r,a),polar(s,a),polar(s,b),polar(r,b)]);
            }
        }
        // A separate central slab keeps grout from running through the compass.
        floor(21,Array.from({length:48},(_,i)=>polar(1.21,i*step)),.002);
        band(ink,1.43,1.64);
        band(brass,1.37,1.43);
        band(enamel,1.21,1.37);
        band(brass,.25,.33);
        for(let i=0;i<8;i++) {
            const a=i*Math.PI/4;
            const inner=polar(.33,a), outer=polar(i%2? .94:1.2,a);
            floor(shade,[inner,polar(.68,a-.31),outer]);
            floor(i%2?edge:brass,[inner,outer,polar(.68,a+.31)]);
        }
    }
    require('./author-wall-art')(style ? style.room : 'G', spans, face);
    return {
        obj:lines.join('\n')+'\n',
        center:lo.map((v,i)=>(v+hi[i])/2),
        half:lo.map((v,i)=>(hi[i]-v)/2)
    };
};

