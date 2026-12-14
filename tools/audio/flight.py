"""Generate the short cartoon effects and seamless flight loops."""
from pathlib import Path
import math, random, struct, wave
out=Path(__file__).resolve().parents[2]/'ui/assets/sfx'
rate=44100
tau=math.tau
def render(name,seconds,level,loop=False):
    rng=random.Random(name)
    n=round(seconds*rate)
    samples=[]
    slow=mid=phase=0
    fade=round(.09*rate) if loop else 0
    for i in range(n+fade):
        t=i/rate
        u=min(1,t/seconds)
        z=rng.uniform(-1,1)
        slow+=.034*(z-slow)
        mid+=.28*(z-mid)
        if name=='shotgun':
            # Short dry crack, hollow body and two muted mechanical transients.
            v=(z-mid)*.88*math.exp(-104*t)+mid*1.85*math.exp(-27*t)+slow*2.9*math.exp(-10*t)
            v+=.58*math.sin(tau*(58*t+1.4*(1-math.exp(-65*t))))*math.exp(-15*t)
            for start in (.245,.365):
                if t>start:v+=(.46*mid+.12*(z-mid))*math.exp(-56*(t-start))
        elif name=='land':
            v=(slow*2.8+mid*.35)*math.exp(-24*t)
            if t>.045:v+=mid*.24*math.exp(-39*(t-.045))
        elif name=='charge':
            phase+=tau*(70+255*u*u+3*math.sin(t*17))/rate
            v=(.10+.86*u)*(.19*math.sin(phase)+.065*math.sin(2.01*phase)+.47*mid+1.2*slow)
        elif name=='rocket':
            v=(1+.11*math.sin(12*t))*(slow*1.6+.31*mid+.045*z)
        elif name=='fire':
            v=(2.1*slow+.87*mid+.13*z)*math.exp(-8*t)+.3*math.sin(tau*(40*t+2*(1-math.exp(-38*t))))*math.exp(-14*t)
        else:
            base=675 if name=='mortar' else 1030
            phase+=tau*(base*(1-.32*u)+6*math.sin(30*t))/rate
            v=.16*math.sin(phase)+.35*mid+.13*slow
            if name=='rainfall':v+=.09*math.sin(1.134*phase)+.07*math.sin(.93*phase)
        samples.append(math.tanh(v))
    if loop:
        for i in range(fade):
            a=i/fade
            samples[i]=samples[i]*a+samples[n+i]*(1-a)
    else:
        for i in range(n):samples[i]*=min(1,i/55,(n-1-i)/1100)
    with wave.open(str(out/(name+'.wav')),'wb') as f:
        f.setparams((1,2,rate,0,'NONE',''))
        f.writeframes(struct.pack('<%dh'%n,*(round(32767*level*x) for x in samples[:n])))
for args in [('land',.21,.36),('shotgun',.62,.76),('charge',1.02,.48),('fire',.39,.67),('rocket',1.8,.27,True),('mortar',2.4,.23,True),('rainfall',1.85,.19,True)]:render(*args)
