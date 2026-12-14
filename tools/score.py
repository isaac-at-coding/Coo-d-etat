"""Regenerate the original mono game audio with numpy and scipy."""
import wave
from pathlib import Path
import numpy as np
from scipy.signal import butter, sosfilt

dest = Path(__file__).resolve().parents[1]/'ui/assets/sfx'
rng=np.random.default_rng(73)
sr=22050
tau=2*np.pi
sin=np.sin
exp=np.exp

def time(sec):
    return np.arange(round(sr*sec))/sr

def noise(t,lo,hi):
    y=sosfilt(butter(2,[lo,hi],btype='bandpass',fs=sr,output='sos'),rng.normal(size=len(t)))
    return y/y.std()

def write(name,y,level,fade=.008):
    y=y.copy()
    n=int(sr*fade)
    ramp=np.linspace(0,1,n)
    y[:n]*=ramp
    y[-n:]*=ramp[::-1]
    with wave.open(str(dest/(name+'.wav')),'wb') as f:
        f.setparams((1,2,sr,0,'NONE',''))
        f.writeframes(np.int16(32767*level*y/abs(y).max()).tobytes())

def add(buf,start,y):
    a=round(sr*start)
    n=min(len(buf)-a,len(y))
    if n>0: buf[a:a+n]+=y[:n]

# Crack, low body and diffuse outdoor reflections. No pitched tail.
t=time(.84)
shot=(1.15*noise(t,2000,9400)*exp(-85*t)+noise(t,280,2500)*exp(-25*t)
      +1.2*noise(t,65,260)*exp(-14*t)+.33*noise(t,100,1350)*exp(-6*t))
for d in [.038,.071,.119,.18]:
    add(shot,d,.13*shot.copy())
write('shotgun',np.tanh(shot*1.3),.43,.0006)
for i,name in enumerate(['splashSmall','splash','splashBig']):
    t=time(.52+.19*i)
    splash=noise(t,1600,7700)*.18*exp(-6*t)+noise(t,110,700)*.45*exp(-11*t)
    for j in range(22+14*i):
        d=rng.uniform(0,.18+i*.11)
        x=time(.14)
        hz=rng.uniform(300,2250) if j else 240-i*57
        add(splash,d if j else .005,(.12 if j else 1)*sin(tau*hz*x*(1+4*x))*exp(-x*(16+hz*.04)))
    write(name,splash,.46+.12*i,.002)
t=time(.49)
write('cry',sin(tau*np.cumsum(415+355*sin(5.8*t)+42*sin(89*t))/sr)*sin(np.pi*t/.49)**2+.03*noise(t,500,2000),.088)
t=time(1.08)
write('charge',(.18+.82*t)*(.45*noise(t,300,3300)+noise(t,75,260)+.5*sin(tau*(77*t+117*t*t))),.24)
t=time(4)
write('rocket',(.87+.12*sin(17*t))*(noise(t,70,370)+.42*noise(t,600,4200)),.22,.035)
for name,hz in [('mortar',830),('rainfall',1430)]:
    y=np.zeros_like(t)
    for off in ([0,.13,.26] if name=='rainfall' else [0]):
        pitch=hz*(.48+.58*exp(-t*1.15)+off*.37+.009*sin(42*t))
        add(y,off,sin(tau*np.cumsum(pitch)/sr)*(.8+.2*sin(22*t))+.16*noise(t,500,3100))
    write(name,y,.087,.04)
t=time(12)
for name,low,high,rate in [('coast',160,3300,3),('gust',95,620,2),('city',54,380,5)]:
    wash=noise(t,low,high)*(.56+.24*sin(tau*t*rate/12)+.17*sin(tau*t*7/12))
    if name=='city': wash+=.13*sin(tau*98*t)
    write(name,wash,.057,.18)

# Two strains of a 2/4 parade march with a softer reprise.
beat=60/112
bars=[
 [74,78,81,0],[83,81,78,76],[74,0,69,73],[76,0,0,69],
 [74,78,81,83],[86,0,85,81],[83,79,76,73],[74,0,0,0],
 [79,0,79,83],[81,78,74,0],[76,79,83,86],[85,0,81,0],
 [83,81,79,78],[76,0,69,73],[74,78,76,73],[74,0,0,0]]
bass=[38,45,38,45,38,42,43,38,43,38,40,45,43,45,45,38]
mix=np.zeros_like(time(64*beat))
for bar in range(32):
    i=bar%16
    for j,note in enumerate(bars[i]):
        pos=(2*bar+j*.5)*beat
        if note and not (16<=bar<20):
            x=time(.19 if j%2 else .234)
            freq=440*2**((note-(12 if bar>=24 else 0)-69)/12)
            ph=tau*freq*x+.11*sin(33*x)
            env=np.minimum(1,x*66)*np.minimum(1,(x[-1]-x)*24)
            add(mix,pos,env*(sin(ph)+.18*sin(2*ph)+.09*sin(3*ph)+.04*noise(x,1600,6000))*.44)
        if j%2==0:
            x=time(.32)
            ph=tau*440*2**((bass[i]+(7 if j else 0)-69)/12)*x
            add(mix,pos,(sin(ph)+.61*sin(2*ph)+.28*sin(3*ph))*exp(-10*x)*np.minimum(1,x*90))
        x=time(.13)
        add(mix,pos,(.29 if j==2 else .083)*noise(x,700,6500)*exp(-30*x))
        if j==3 and i%4==3:
            add(mix,pos+.13,.21*noise(x,500,5400)*exp(-29*x))
add(mix,.067,mix.copy()*.115)
write('march',mix,.116,.002)

# A soft scuff after knockback, without a tonal hit marker.
t=time(.21)
write('land',(noise(t,75,250)+.3*noise(t,430,2200))*exp(-24*t),.19,.002)
