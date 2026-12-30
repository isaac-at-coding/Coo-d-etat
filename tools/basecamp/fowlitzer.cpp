// Offline 3x reconstruction of the shared blast. Build with Qt Gui and run from repo root.
#include <QtGui/QImage>
#include <QtCore/QDir>
#include <cmath>
#include <algorithm>

static double cubic(double d) {
    const double x=std::abs(d);
    // Sharper Keys cubic. Limit ringing to the local colour range below.
    constexpr double a=-0.85;
    if(x<1) return ((a+2)*x-(a+3))*x*x+1;
    return a*(x-1)*(x-2)*(x-2);
}
int main(){
    const QString base="ui/qml/assets/";
    QDir().mkpath(base+"fowlitzer");
    for(int n=1;n<=24;++n){
        QString file=QString("/explosion_%1.png").arg(n,2,10,QChar('0'));
        QImage in=QImage(base+"explosions"+file).convertToFormat(QImage::Format_RGBA8888_Premultiplied);
        if(in.isNull())return 1;
        QImage out(in.size()*3,in.format());
        for(int y=0;y<out.height();++y){
            auto row=out.scanLine(y);
            for(int x=0;x<out.width();++x){
                double u=(x-1)/3.,v=(y-1)/3.;
                int ix=std::floor(u),iy=std::floor(v);
                double sum[4]={};
                int lo[4]={255,255,255,255},hi[4]={};
                for(int j=-1;j<=2;++j){
                    auto src=in.constScanLine(std::clamp(iy+j,0,in.height()-1));
                    for(int i=-1;i<=2;++i){
                        auto p=src+4*std::clamp(ix+i,0,in.width()-1);
                        double weight=cubic(u-ix-i)*cubic(v-iy-j);
                        for(int c=0;c<4;++c){
                            sum[c]+=weight*p[c];
                            if(i>=0 && i<=1 && j>=0 && j<=1){
                                lo[c]=std::min(lo[c],int(p[c]));
                                hi[c]=std::max(hi[c],int(p[c]));
                            }
                        }
                    }
                }
                for(int c=3;c>=0;--c)
                    row[4*x+c]=std::min(c==3?255:int(row[4*x+3]),std::clamp(qRound(sum[c]),lo[c],hi[c]));
            }
        }
        if(!out.convertToFormat(QImage::Format_RGBA8888).save(base+"fowlitzer"+file))return 2;
    }
}
