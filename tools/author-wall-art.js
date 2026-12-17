// Wall coordinates are metres along the solid span, up, and into the room.
// Guide arrows point to a neighbouring doorway as seen facing the panel.
const panels = {
    A: [['N',0,-19.56,1.67,2.36,1.24,'sun']],
    B: [['N',25,6,1.68,2.54,1.27,'leaf']],
    C: [['N',20.85,22.5,1.92,2.14,.71,'PORCH'],
        ['X',26.85,12.45,2.14,2.05,1.18,'ridge'],
        ['X',26.85,15.25,2.14,2.05,1.18,'moon']],
    D: [['X',39,12.7,1.92,2.16,.72,'STUDIO']],
    F: [['X',27.15,26.94,2.18,1.73,.69,'GALLERY'],
        ['N',34,36.94,2.08,2.17,1.5,'study']],
    G: [['X',12.15,22.84,2.06,1.91,1.33,'moon'],
        ['X',12,27.62,2.06,2.16,1.33,'ridge'],
        ['X',12,35.04,2.08,1.17,1.17,'urn'],
        ['N',37.85,15.1,1.91,1.84,.68,'HALL']],
    H: [['X',12,43,2.14,2.11,1.56,'urn'],
        ['N',45.85,21.05,2.47,2.47,.78,'DOCK']],
    I: [['N',54,3.56,1.62,2.09,.78,'EXIT'],
        ['N',54,24.89,1.62,2.28,.78,'crate']],
};

// Five-row lettering. Merge each run into a single colour face.
const glyphs = {
    A:'25755', C:'34443', D:'65556', E:'74647', G:'34753', H:'55755',
    I:'72227', K:'55655', L:'44447', O:'25552', P:'65644', R:'65655',
    S:'34216', T:'72222', U:'55552', X:'55255', Y:'55222',
};

module.exports = function wallArt(room, spans, face) {
    for (const [axis, plane, u, y, w, h, motif] of panels[room]) {
        // A full-height solid backing must contain the entire panel with jamb clearance.
        const backing = spans.filter(s => s.axis === axis && Math.abs(s.plane-plane)<1e-5 &&
            s.low===0 && s.high>y+h/2 && s.start+.06<=u-w/2 && s.end-.06>=u+w/2);
        if (backing.length!==1) throw Error('Check wall backing: '+room+' '+motif);
        const inward=backing[0].inward;
        const right=axis==='X' ? inward : -inward;
        function point(x,t,d) {
            if (Math.abs(x)>w/2+.0001 || Math.abs(t)>h/2+.0001 || d>.19)
                throw Error('Wall art out of bounds: '+room+' '+motif);
            const a=u+right*x, b=plane+d*inward;
            return axis==='X' ? [b,y+t,-a] : [a,y+t,-b];
        }
        // Convex facets, wound towards the observer even on the opposite wall.
        function plate(color,d,points,back) {
            const area=points.reduce((sum,[x,t],i)=>{
                const [a,b]=points[(i+1)%points.length];
                return sum+x*b-t*a;
            },0);
            if (area<0) points.reverse();
            const ring=z=>points.map(([x,t])=>point(x,t,z));
            const front=ring(d);
            if (back!==undefined) {
                const rear=ring(back);
                for(let i=0;i<front.length;i++) {
                    const j=(i+1)%front.length;
                    face(color,[rear[i],rear[j],front[j],front[i]]);
                }
            }
            face(color,front);
        }
        const rect=(c,d,x,t,a,b,back)=>plate(c,d,[[x-a/2,t-b/2],[x+a/2,t-b/2],
            [x+a/2,t+b/2],[x-a/2,t+b/2]],back);
        const disc=(c,d,x,t,r,back)=>plate(c,d,Array.from({length:24},(_,i)=>{
            const a=Math.PI*i/12;
            return [x+r*Math.cos(a),t+r*Math.sin(a)];
        }),back);
        const dark=28, gold=11, pale=27, green=19;
        rect(9,.112,0,0,w,h,.005);
        rect(dark,.12,0,0,w-.065,h-.065);
        rect(26,.123,0,0,w-.126,h-.126);
        rect(13,.126,0,0,w-.16,h-.16);

        if (motif===motif.toUpperCase()) {
            const left=motif==='EXIT' || motif==='STUDIO';
            const unit=Math.min(.057,(w-.78)/(motif.length*4-1));
            const start=-(motif.length*4-2)*unit/2;
            for(const [index,key] of [...motif].entries()) {
                [...glyphs[key]].forEach((row,j)=>{
                    for(let a=0;a<3;) {
                        if(!(Number(row)&(4>>a))) { a++; continue; }
                        let b=a+1;
                        while(b<3 && (Number(row)&(4>>b))) b++;
                        rect(pale,.134,start+(index*4+(a+b-1)/2)*unit,(2-j)*unit,(b-a)*unit,unit);
                        a=b;
                    }
                });
            }
            const sign=left?-1:1, offset=sign*(w/2-.233);
            for(const z of [-1,1]) plate(gold,.134,[[offset+.1*sign,0],[offset-.03*sign,0],
                [offset-.125*sign,.14*z],[offset-.005*sign,.14*z]]);
            const x=-offset;
            disc(gold,.131,x,0,.14);
            disc(dark,.134,x,0,.113);
            if (motif==='PORCH' || motif==='EXIT') {
                rect(pale,.137,x,0,.116,.145);
                rect(dark,.14,x,-.022,.059,.102);
            } else if (motif==='DOCK') {
                rect(pale,.137,x,0,.137,.129);
                rect(dark,.14,x,0,.033,.13);
            } else if (motif==='STUDIO') {
                plate(pale,.137,[[x-.075,-.035],[x+.019,.08],[x+.067,.044],[x-.018,-.07]]);
                disc(green,.14,x+.047,.056,.034);
            } else if (motif==='HALL') {
                disc(pale,.137,x,-.018,.062);
                rect(pale,.14,x,.047,.068,.067);
            } else {
                rect(pale,.137,x,0,.16,.115);
                plate(16,.14,[[x-.068,-.047],[x,.032],[x+.068,-.047]]);
            }
            continue;
        }

        const a=w/2-.088, b=h/2-.088;
        if (motif==='sun' || motif==='leaf') {
            // Projecting bronze petals with a raised hub and carved side faces.
            const count=motif==='sun'?12:8;
            disc(16,.14,0,0,b*.92,.125);
            for(let i=0;i<count;i++) {
                const angle=i*2*Math.PI/count;
                const polar=(r,s)=>[b*(r*Math.cos(angle)-s*Math.sin(angle)),
                    b*(r*Math.sin(angle)+s*Math.cos(angle))];
                plate(i%2?gold:pale,.176,[polar(.18,0),polar(.5,.115),
                    polar(.85,0),polar(.5,-.115)],.139);
            }
            disc(10,.185,0,0,b*.23,.14);
            for(const side of [-1,1]) for(const j of [-1,0,1])
                rect(26,.158,side*(a+b)/2,j*.099,(a-b)*(.8-.23*Math.abs(j)),.041,.125);
        } else if (motif==='moon' || motif==='ridge') {
            const s=motif==='moon'?1:-1;
            disc(gold,.13,s*a*.43,b*.42,.36*b);
            rect(17,.132,0,-.55*b,2*a,.9*b);
            for(const [c,d,x,z,height] of [[6,.134,-1,.36,.83],[18,.136,-.54,.8,.5],
                    [16,.138,.04,1,.34],[12,.14,-1,.11,.21]]) {
                plate(c,d,[[s*a*x,-.26*b],[s*a*(x+z)*.5,height*b],[s*a*z,-.26*b]]);
            }
            for(let i=0;i<4;i++) rect(i%2?19:26,.143,s*(.44-.1*i)*a,
                -(i*.16+.37)*b,a*(.5-.08*i),.04);
            for(let i=0;i<3;i++) rect(7,.139,-s*a*(.67-.14*i),b*(.39+.17*i),a*.34,.036);
        } else if (motif==='crate') {
            for(const s of [-1,1]) {
                rect(7,.135,.66*s,0,.36,.34);
                rect(20,.14,.66*s,0,.061,.34);
            }
            for(const x of [-.16,.16]) {
                rect(gold,.135,x,-.12,.23,.057);
                rect(gold,.135,x,.035,.065,.27);
                plate(gold,.135,[[x-.115,.11],[x+.115,.11],[x,.237]]);
            }
        } else {
            // Two-tone silhouette based on the local celadon profile.
            const study=motif==='study';
            disc(study?21:10,.13,0,0,b*.9);
            for(const side of [-1,1]) for(let i=0;i<3;i++)
                rect(i===1?gold:7,.134,side*a*.72,(i-1)*b*.24,a*(i===1?.38:.26),.04);
            const profile=[[-.75,.28],[-.62,.22],[-.28,.49],[.04,.51],[.33,.35],
                [.45,.17],[.64,.17],[.73,.31],[.81,.31]];
            for(let i=1;i<profile.length;i++) {
                const [y0,r0]=profile[i-1],[y1,r1]=profile[i];
                for(const side of [-1,1]) {
                    plate(study?(side<0?27:7):(side<0?green:16),.141,
                        [[0,y0*b],[side*r0*b,y0*b],[side*r1*b,y1*b],[0,y1*b]]);
                }
            }
            rect(26,.145,0,.69*b,b*.54,.038);
            rect(26,.145,0,-.72*b,b*.55,.043);
        }
    }
};
