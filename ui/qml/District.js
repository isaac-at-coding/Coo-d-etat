.pragma library

// Draw only the destructible layer. The lower bleed keeps cliffs running off screen.
function paint(c,level,bottom) {
    const city=level.env===2,hm=level.heightmap
    let seed=193+hm[104]
    function rand(){seed=seed*16807%2147483647;return seed/2147483647}
    function rect(col,x,y,w,h){c.fillStyle=col;c.fillRect(x,y,w,h)}
    function poly(col,p){
        c.beginPath();c.moveTo(p[0],p[1])
        for(let j=2;j<p.length;j+=2)c.lineTo(p[j],p[j+1])
        c.closePath();c.fillStyle=col;c.fill()
    }
    function line(col,w,x,y,u,v){c.lineWidth=w;c.strokeStyle=col;c.beginPath();c.moveTo(x,y);c.lineTo(u,v);c.stroke()}
    function gradient(y,h,a,b){
        const g=c.createLinearGradient(0,y,0,y+h)
        g.addColorStop(0,a);g.addColorStop(1,b);return g
    }
    for(let i=0;i<level.districts.length;i++){
        const [l,r,y]=level.districts[i], w=r-l
        c.save()
        c.beginPath();c.moveTo(l,bottom)
        for(let x=l;x<r;x++) c.lineTo(x,hm[x])
        c.lineTo(r,hm[r-1]);c.lineTo(r,bottom);c.closePath();c.clip()
        if(city){
            const brick=["#975548","#92594d","#75525a","#9f604a"][i%4]
            rect(gradient(y,308,brick,"#312e40"),l,y,w,bottom)
            for(let row=0;row<55;row++){
                for(let x=l-8*(row%2);x<r;x+=16){
                    rect(rand()<.5?"rgba(51,31,53,0.122)":"rgba(253,162,117,0.129)",x,y+row*7,15,6)
                }
            }
            const n=Math.max(2,Math.floor((w-12)/32)), stride=(w-12)/n
            for(let v=y+23;v<bottom;v+=42){
                rect("rgba(59,40,59,0.380)",l,v+29,w,2)
                for(let k=0;k<n;k++){
                    const x=l+6+stride*k+(stride-19)/2
                    rect("#4c3540",x-2,v-2,23,30)
                    rect(gradient(v,28,"#182638","#445566"),x,v,19,26)
                    if(rand()<.24)rect(gradient(v,25,"#ffac50","#ffdd8c"),x+1,v+1,17,24)
                    rect("#293347",x+9,v,1.7,26)
                    rect("#252c3d",x,v+10,19,2)
                    rect("#39313f",x-3,v+26,25,4)
                    rect("#9e8580",x-3,v+26,25,1.4)
                    rect("#be9071",x-2,v-3,23,2.5)
                }
            }
            for(let x of [l+3,r-8]){
                rect("#492f38",x,y,6,bottom)
                rect("#725752",x,y,4,bottom)
                rect("rgba(219,153,116,0.333)",x,y,1.3,bottom)
                for(let v=y+18;v<bottom;v+=30)rect("#393442",x-1,v,7,3)
            }
            if(i%3===1){
                const x=r-38
                rect("#283240",x,y+12,3,bottom);rect("#283240",x+21,y+12,3,bottom)
                for(let v=y+15;v<bottom;v+=9)rect("#303746",x,v,23,2)
                for(let v=y+51;v<bottom;v+=84){
                    rect("#222c3b",x-9,v,45,5);rect("#283240",x-8,v-14,43,2)
                    for(let u=x-8;u<=x+35;u+=7)rect("#283240",u,v-14,1.6,14)
                }
            }
            rect("#342b38",l,y,w,15);rect("#66707b",l,y-4,w,15)
            rect("#42495a",l,y+7,w,4);rect("#b2b2a8",l,y,w,3)
            for(let x=l;x<r;x+=29)rect("#3e4554",x,y,1.3,8)
            for(let x of [l,r-5])rect("#dfbc87",x,y-4,5,4)
        }else{
            rect(gradient(y,325,"#d96a36","#6b2c3e"),l,y,w,bottom)
            for(let v=y+18;v<bottom;v+=13+rand()*24){
                const t=rand()*15+4
                poly(rand()<.5?"rgba(126,48,52,0.302)":"rgba(255,164,74,0.412)",[l,v,r,v-6,r,v+t,l+w*.35,v+t+3,l,v+t])
                rect("rgba(255,190,101,0.235)",l,v,w,1.6)
            }
            for(let j=0;j<14;j++){
                const x=l+rand()*w,v=hm[Math.floor(x)]+rand()*180
                poly("rgba(102,41,56,0.251)",[x,v,x+rand()*28,v-3,x+4,v+rand()*98])
            }
            for(let x=l;x<r;x++){
                let d=Math.min(x-l,r-1-x), h=hm[x]
                if(d<13)rect(d<4?"rgba(80,38,57,0.447)":"rgba(126,51,54,0.306)",x,h,1,bottom)
                rect("#7b3031",x,h,1,18+4*Math.sin(x*.17))
                rect("#b9512c",x,h,1,13+3*Math.sin(x*.17))
                rect("#f08c3f",x,h,1,8+2*Math.sin(x*.21))
                rect("#ffcc74",x,h,1,3+rand()*1.6)
            }
            for(let j=0;j<38;j++){
                const x=l+rand()*w,v=hm[Math.floor(x)]+20+rand()*221
                poly("rgba(113,49,59,0.533)",[x,v,x+7,v-2,x+10,v+3,x+3,v+4])
            }
            for(let x=l+18;x<r-10;x+=23+rand()*24){
                const v=hm[Math.floor(x)]+7
                line("#fbb361",1.8,x,v,x+8,v+1)
            }
        }
        c.restore()
        if(!city && i%2===0){
            // Small desert scrub on the skyline, outside the walking lane.
            const x=r-10,v=hm[x]+1
            c.save();c.lineCap="round"
            for(let k=0;k<2;k++){
                const ink=k?"#85ac64":"#466f54",a=k?2:6
                line(ink,a,x-k,v,x-k,v-24)
                for(let side of [-1,1]){
                    const u=v-8-(side+1)*3
                    line(ink,a,x,u,x+side*7,u)
                    line(ink,a,x+side*7,u,x+side*7,u-7)
                }
            }
            c.restore()
        }
    }
    for(const [x,y,w,h,type] of level.blocks){
        if(type===9)continue
        if(type===10){
            rect("#364454",x,y,w,h)
            rect("#98a0a1",x,y,w,2)
            for(let d=2;d<w-3;d+=6)rect("#c29750",x+d,y+3,3,2)
            continue
        }
        if(type===7){
            // Support stays and a hanging hoist are trim on the solid steel boom.
            const mast=x+3
            line("#503e39",1.5,mast,y+3,mast-37,y+h)
            line("#503e39",1.5,mast,y+3,mast+87,y+h)
            line("#503e39",1.5,mast,y+3,mast+151,y+h)
            line("#503e39",1.6,mast+127,y+h+8,mast+127,y+h+44)
            rect("#433437",mast+122,y+h+42,10,8)
            rect("#ffb12f",mast+123,y+h+43,8,5)
            c.beginPath();c.arc(mast+127,y+h+54,4,-1.57,3.25)
            c.lineWidth=2;c.strokeStyle="#433437";c.stroke()
            rect("#be5a1f",x,y,w,h);rect("#ffca49",x,y,w-2,h)
            rect("#ce4636",x-1,y,8,5)
        }else if(type===8){
            rect("#472f36",x,y,w,h);rect("#ae6140",x+2,y,w-5,h)
            for(let d=4;d<h;d+=6)rect("#753d38",x+2,y+d,w-5,1)
            rect("#4b4145",x,y,w,6);rect("#aaa495",x,y,w,2)
        }else if(type===6){
            rect("#913638",x,y,w,h);rect("#d65f2e",x,y,w,h-3);rect("#ffcb70",x,y,w,3)
            for(let u=x+10;u<x+w;u+=14)line("#883636",1.3,u,y+5,u+3,y+11)
        }else if(type===5){
            rect("#393948",x,y,w,h);rect("#69757c",x,y,w,h-3);rect("#c6c3b6",x,y,w,3)
            for(let v=y+5;v<y+h-2;v+=3)rect("#293849",x+4,v,w-8,2)
        }else{
            rect("#80401e",x,y,w,h)
            rect("#f6a522",x+1,y+1,w-2,h-2)
            if(type===1 || type===2){
                const tower=type===1,step=tower?14:10
                for(let d=1;d+step<=(tower?h:w);d+=step){
                    const u=x+(tower?2:d),v=y+(tower?d:2),a=tower?w-4:step,b=tower?step:h-4
                    rect("#624037",u,v,a,b)
                    line("#ffd059",1.8,u,v,u+a,v+b)
                    if(tower)line("#ec9b1c",1.8,u+a,v,u,v+b)
                }
                rect("#ffdf77",x,y,w,1.5)
            }else if(type===4){
                rect("#24394a",x+2,y+2,w-4,h-7);rect("#659dae",x+3,y+3,8,8)
                rect("#fff29c",x+13,y+3,3,8)
            }else{
                for(let j=0;j<3;j++)poly("#483640",[x+1+j*6,y+11,x+5+j*6,y+3,x+9+j*6,y+3,x+5+j*6,y+11])
            }
        }
    }
}

// The heatwave ledges are part of the same destructible canvas as the ground.
function shade(c,level){
    for(const [x,y,w,h,type] of level.blocks||[]){
        if(type!==9)continue
        c.save()
        c.translate(x,y)
        const city=level.env===2, canyon=level.env===1
        c.fillStyle=city?"#354255":canyon?"#803334":"#77412e"
        c.fillRect(0,0,w,h)
        c.fillStyle=city?"#70818c":canyon?"#db7434":"#bb6634"
        c.fillRect(0,1,w,h-3)
        c.fillStyle=city?"#c8d2d2":canyon?"#ffce7b":"#94d344"
        c.fillRect(0,0,w,3)
        c.fillStyle=city?"#eeb448":canyon?"#ac4b2e":"#874d32"
        for(let j=3;j<w-2;j+=9)c.fillRect(j,4,city?4:2,2)
        c.restore()
    }
}
