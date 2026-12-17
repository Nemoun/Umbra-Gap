// Regional wall sections use metres along a real solid span, height and inward relief.
// Keep new surfaces behind the 35 cm player radius. Never bridge an opening.
const {courtyardLanterns} = require('./level-v2-play');
module.exports = function regionalTrim(room) {
    const wood=room==='F', dock=room==='I', outside='AB'.includes(room);
    function wall({start:a,end:b,axis,plane,low,high:h,internal,window,returnWall}, {bar,point,quad}) {
        const w=b-a;
        if(w<.09) return;
        const frame=(color,l,r,y,t,d,s)=>{
            if(r-l<2*s || t-y<2*s) return;
            bar(color,l,r,y,y+s,d);
            bar(color,l,r,t-s,t,d);
            for(const u of [l,r-s]) bar(color,u,u+s,y+s,t-s,d);
        };
        const bays=(width,fn)=>{
            const count=Math.max(1,Math.round(w/width));
            for(let i=0;i<count;i++) fn(a+w*i/count,a+w*(i+1)/count,i);
        };
        if(returnWall) {
            bar(4,a,b,low,h-.28,.041);
            bar(26,a,b,h-.28,h-.19,.126);
            bar(5,a,b,h-.19,h-.085,.176);
            bar(26,a,b,h-.085,h,.112);
            bays(3.5,(l,r)=>{
                if(r-l>.35) {
                    bar(6,l,l+.19,low,h-.28,.102);
                    bar(26,l,l+.23,h-.49,h-.28,.119);
                }
            });
            return;
        }
        if(window) {
            if(low===0) {
                bar(4,a,b,0,.24,.092);
                bar(26,a,b,.24,.32,.116);
                bar(5,a,b,.32,h-.1,.063);
                bar(26,a,b,h-.1,h,.124);
            } else {
                bar(4,a,b,low,h-.21,.076);
                bar(26,a,b,h-.21,h-.105,.126);
                bar(5,a,b,h-.105,h,.176,.024);
            }
            return;
        }
        if(outside) {
            // D2 already contains W1 and the central crown. End the wings at its returns.
            const facade=room==='B' && axis==='X' && plane>11;
            const l=facade && a>=21 ? Math.max(a,21.39) : a;
            const r=facade && a<21 ? Math.min(b,12.61) : b;
            if(r-l<.12 || low>0) return;
            const top=h-.31;
            bar(4,l,r,0,.24,.092);
            bar(26,l,r,.24,.32,.116);
            bar(4,l,r,top,h-.21,.076);
            bar(26,l,r,h-.21,h-.105,.126);
            bar(5,l,r,h-.105,h,.176,.024);
            const count=Math.max(1,Math.round((r-l)/(internal?2.65:3.65)));
            const piers=[l+.15,r-.15];
            for(let i=1;i<count;i++) piers.push(l+(r-l)*i/count);
            if(room==='A' && axis==='N' && plane>6.8 && b<=0) {
                piers.length=0;
                piers.push(l+.16,...courtyardLanterns.map(p=>p[0]),r-.16);
                for(const [x] of courtyardLanterns) piers.push(x+3.6);
            }
            piers.sort((x,y)=>x-y);
            for(let i=0;i<piers.length;i++) {
                const x=piers[i], next=piers[i+1];
                if(x-.15<l-1e-6 || x+.15>r+1e-6) continue;
                bar(6,x-.117,x+.117,.32,top,.105,.016);
                bar(5,x-.15,x+.15,0,.51,.15);
                bar(26,x-.15,x+.15,top-.19,top,.15);
                if(!next || next-x<.62) continue;
                const p=x+.13,q=next-.13;
                for(let row=0;row<(facade?3:2);row++) {
                    const blocks=Math.ceil((q-p)/1.22);
                    const step=(q-p)/blocks;
                    for(let j=0;j<blocks+row%2;j++) {
                        const u=p+step*(j-.5*(row%2));
                        bar(4+(j+row+i)%2,Math.max(p,u),Math.min(q,u+step)-.012,
                            .33+row*.24,.56+row*.24,.069,.014);
                    }
                }
                if(facade && q-p>1.03) {
                    // Solid recessed bays on blind masonry, not false panes.
                    const m=(p+q)/2;
                    bar(4,p+.09,q-.09,1.15,top-.24,.045);
                    frame(26,p+.08,q-.08,1.13,top-.22,.083,.086);
                    bar(7,p+.03,q-.03,1.06,1.18,.135);
                    for(let j=-1;j<=1;j++) {
                        const x=m+.165*j;
                        bar(17,x-.054,x+.054,1.41,top-.47-.19*Math.abs(j),.073);
                    }
                    bar(25,p,q,top-.13,top-.065,.06);
                } else if(q-p>1) {
                    frame(6,p+.09,q-.09,.92,top-.16,.039,.053);
                }
            }
            return;
        }
        const base=wood?28:dock?0:12, trim=wood?2:dock?21:16, cap=wood?1:dock?22:7;
        if(h>2.5 && h-low>.29) {
            bar(base,a,b,h-.2,h,.115);
            bar(cap,a,b,h-.26,h-.18,.139);
            bar(dock?20:10,a,b,h-.145,h-.1,.122);
        }
        if(low>0) {
            if(h-low>.54) bar(trim,a,b,low+.145,low+.23,.09);
            return;
        }
        bar(base,a,b,0,.19,.081);
        bar(cap,a,b,.19,.235,.092);
        const rail=wood?1.02:dock?.73:room==='D'?.96:1.13;
        if(h>rail+.07) {
            bar(trim,a,b,rail-.076,rail+.062,.082);
            bar(dock?23:10,a,b,rail-.052,rail-.011,.095);
        }
        if(dock) {
            if(h<2) return;
            bays(3.65,(l,r)=>{
                if(r-l<.53) return;
                const x=(l+r)/2;
                bar(20,x-.13,x+.13,.24,h-.27,.084);
                for(const t of [x-.13,x+.075]) bar(22,t,t+.055,.24,h-.27,.109);
                for(const y of [.24,h-.59]) bar(21,x-.18,x+.18,y,y+.315,.123);
                bar(28,x-.17,x+.17,.56,1.29,.119);
                for(let j=0;j<3;j++) {
                    const y=.59+.2*j;
                    quad(11,point(x-.16,y,.121),point(x+.16,y+.15,.121),
                        point(x+.16,y+.245,.121),point(x-.16,y+.095,.121));
                }
                bar(21,l,r,2.04,2.12,.057);
            });
            return;
        }
        const t=Math.min(h-.11,rail-.101);
        bays(wood?.42:1.55,(l,r,i)=>{
            if(r-l<.25 || t<.45) return;
            if(wood) {
                bar(i%3?1:2,l+.006,r-.006,.24,t,.051);
                bar(28,l+.025,l+.058,.26,t-.02,.055);
            } else {
                bar(16,l+.024,r-.024,.25,t,.043);
                frame(18,l+.07,r-.07,.3,t-.05,.056,.046);
                if(r-l>.7) frame(12,l+.14,r-.14,.37,t-.116,.052,.033);
            }
        });
        if(h<2 || w<.39) return;
        bays(wood?3:3.45,(l,r,i)=>{
            const y=rail+.07;
            if(!wood && r-l>1.1) {
                frame(18,l+.23,r-.23,y+.19,h-.51,.038,.055);
                bar(10,(l+r)/2-.14,(l+r)/2+.14,h-.546,h-.476,.048);
            }
            for(const x of i===0?[l+.087,r-.087]:[r-.087]) {
                bar(trim,x-.077,x+.077,.235,h-.265,.089);
                bar(cap,x-.087,x+.087,y,y+.122,.115);
                bar(wood?21:cap,x-.087,x+.087,h-.502,h-.265,.121);
                if(wood) {
                    bar(22,x-.055,x+.055,h-.459,h-.392,.136);
                    const sign=x<l+.1?1:-1;
                    const brace=[[.077,.77],[.077,.65],[.36,.265],[.49,.265]];
                    if(r-l>1.15) {
                        const corners=brace.map(([u,v])=>point(x+u*sign,h-v,.076));
                        quad(1,...(sign===1?corners.reverse():corners));
                    }
                }
                else bar(10,x-.021,x+.021,y+.122,h-.51,.097);
            }
        });
    }
    function floor({floor,border,strip}) {
        function ring(x,n,r,s,c,segments=32) {
            const p=(radius,i)=>[x+radius*Math.cos(i*Math.PI*2/segments),n+radius*Math.sin(i*Math.PI*2/segments)];
            for(let i=0;i<segments;i++)
                floor(c,[p(r,i),p(s,i),p(s,i+1),p(r,i+1)]);
        }
        if(room==='A') {
            for(const [x,n] of courtyardLanterns) {
                ring(x,n,.04,.238,4,8);
                ring(x,n,.238,.31,26,8);
            }
            ring(-24.1,1.4,1.05,1.26,5);
            ring(-24.1,1.4,1.26,1.34,26);
            for(const n of [1.23,10.56]) strip(26,8.48,11.1,n,n+.14);
        } else if(room==='B') {
            for(const n of [11.26,11.48]) strip(25,8.5,11.08,n,n+.09);
        } else if(wood) {
            // Worn varnish at the worktable, with end-grain edging around its feet.
            border(1,30.11,32.84,24.4,27.8,.087);
            for(let i=0;i<18;i++) {
                const x=32.94+.56*Math.sin(i*13)**2,n=25+.14*i;
                floor(i%4?1:2,[[x,n],[x+.035,n],[x+.08,n+.16],[x+.03,n+.21]]);
            }
        } else if(dock) {
            // Broken tyre prints on the loading apron only, away from the working rails.
            for(const n of [47.2,48.65]) for(let i=0;i<27;i++) {
                const x=25.65+i*.205;
                const t=n+.036*(x-26)**2;
                if(i%7===3 || i%9===0) continue;
                floor(i%3?5:6,[[x,t],[x+.126,t+.05],[x+.12,t+.173],[x-.01,t+.11]]);
            }
        } else {
            const [x0,x1,n0,n1]=room==='C'?[12,27,11,21]:room==='D'?[27,39,11,21]:[12,27,38,46];
            for(const [c,d,t] of [[12,.34,.136],[10,.515,.045],[16,.61,.075]])
                border(c,x0+d,x1-d,n0+d,n1-d,t);
            if(room==='D') return;
            const [x,n,r]=room==='H'?[23.9,42.5,1.84]:[14.54,17,1.37];
            ring(x,n,r-.19,r,12);
            ring(x,n,r-.26,r-.19,10);
            ring(x,n,r-.37,r-.26,16);
            if(room==='C') {
                ring(x,n,.12,.21,10);
                const p=(s,a)=>[x+s*Math.cos(a),n+s*Math.sin(a)];
                for(let i=0;i<8;i++) {
                    const a=i*Math.PI/4, tip=p(i%2?.66:.98,a);
                    floor(18,[p(.21,a),p(.47,a-.31),tip]);
                    floor(10,[p(.21,a),tip,p(.47,a+.31)]);
                }
            }
        }
    }
    return {room,wall,floor};
};

