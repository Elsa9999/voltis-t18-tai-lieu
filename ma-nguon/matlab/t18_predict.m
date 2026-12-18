function [out,state] = t18_predict(raw,w,state)
% Native MATLAB, from ADC to one T18 decision. Send [] as state at session start.
% Code is 28*F+14*L+7*T+D, -1 means do not display.
if nargin<3 || isempty(state)
    state=struct('last',[],'prev',[],'slot',0,'valid',false(512,1),...
      'fp',zeros(512,12),'votes',zeros(512,8));
end
assert(isequal(size(raw),[4000 3]) && isa(raw,'int16'));
if isequal(raw,state.last),out=state.prev;out.duplicate=true;return;end
q=t18_spectrum(raw);
q.u=real(q.V(1))/2200; q.s=max(.5,q.u);
q.J=q.I; q.J(1)=q.I(1)*exp(-1i*pi/180*.35*(q.f-50));
[~,k]=min(sum((w.centers-abs(q.J(1:2)).*[1 3]/q.s).^2,2)); d=k-1;
[c,edge]=t18_features(raw,q,d);
if ismember(d,[1,3,4,5])
    z=half(q,d,w,edge);
else
    z=general(q,d,w,c);
end
assert(all(isfinite(z)));
h=28*((z(1)>=.335)+(z(1)>=(1+.67)/2))+14*(z(2)>=.5)+7*(z(3)>=.5)+d;
forced=h;
if q.reason,h=-1;end
p=0;
if h>=0 && (d==4||d==5)
    p=trans(q,d,w,z);
end
[a,state]=history(q,h,z(1),w,p,state);
if a(2)>=0,forced=a(2);end
out=struct('reason',q.reason,'d',d,'g4c',h,'n17',a(1),'t18',a(2),'forced',forced,...
 'neg',a(3),'pos',a(4),'extra',a(5),'f',q.f,'u',q.u,'x',z(1),'lamp',z(2),'pc',z(3),'p',p,'duplicate',false);
state.last=raw;state.prev=out;
end

function x=rv(z)
x=[real(z) imag(z)];
end
function y=canonical(a,q)
if real(a(2))>0,a(2:2:end)=-a(2:2:end);end
y=a/q.s;
end
function y=sinn(x)
y=ones(size(x));m=x~=0;y(m)=sin(pi*x(m))./(pi*x(m));
end
function y=proj(j,k,h2,cut)
if h2, ang=.5*angle(-j(2)/k(1));else,ang=angle(j(1));end
a=j.*exp(-1i*ang*(1:19));
o=a(1:2:end);e=a(2:2:end)./k;
u=(1:2:19).';v=2:2:18;
if cut==1
    y=o*sinn((u-v)/2)+conj(o)*sinn((u+v)/2)+e;
else
    c=cut/2;avg=sinn(u*c)*sinn(v*c);
    y=o*(sinn((u-v)*c)-avg)+conj(o)*(sinn((u+v)*c)-avg);
    avg=sinn(v.'*c)*sinn(v*c);
    y=y+e*(sinn((v.'-v)*c)-avg)+conj(e)*(sinn((v.'+v)*c)-avg);
end
end
function x=angular(j)
x=.15*rv(j(1:2:end).*exp(-1i*angle(j(1))*(1:2:19)));
end
function z=half(q,d,w,edge)
k=d+1;j=canonical(q.J,q);
x0=[rv(proj(j,w.h0k(k,:),true,1)) .15*rv(j(1:2:end))];
x1=rv(proj(j,w.h1k(k,:),false,.7));
f=x0*w.h0B(k,:).'+w.h0c(k); l=x1*w.h1B(k,:).'+w.h1c(k);
lamp=l>=.5; on=f>=.335;
t=x0*w.tc(k,:).'+w.ti(k,1+2*lamp+on)-.75*lamp*((w.tu/q.s)^2-1);
if d==4
    edge(1)=edge(1)*exp(-1i*pi/180*.35*(q.f-50));j=canonical(edge,q);
    y=j.*exp(-1i*pi/180*4./(1:19));
    x=[rv(proj(y,w.ek,false,1)) angular(j) sqrt(8)*rv(j(2:2:end))];
    g=1+2*lamp+(t>=.5);v=x*w.ew(g,:).'+w.eb(g);
    a=[l t f v 1]*w.ga4(:);if abs(a)>2,on=a>=0;end
    sp=[l t f-v 1]*w.sp4(:);
    if on,r=max(.335,v+.25*max(-.12,min(.12,sp)));else,r=min(.334,f);end
    if r>=.335&&lamp&&t<.5&&(r>=.67||f>=1),r=max(f,r);end
    f=r;
elseif on
    x=[rv(proj(j,w.h0k(k,:),false,1)) angular(j)];
    g=1+4*floor((d-1)/2)+2*lamp+(t>=.5);
    m=(x*w.mc(g,:).'+w.mi(g))*(w.mu/q.s)^.75;
    f=max(.335,.5*(m+f));
end
z=[f,l,t];
end

function m=linear(q,d,w)
a=w.inv(d+1,1)-w.inv(1,1);
m.u=q.s;m.g=abs(a)/2200;m.G=m.g*exp(1i*angle(a)./(1:2:19));
m.J=q.J(1:2:end)/q.s;m.V=q.V(1:2:end)/q.s;m.E=q.V(2:2:end)/q.s;
m.S=m.J-m.G.*m.V;m.U=[(q.s-1)*2200,(q.f-50)*100];
end
function y=fisher(x,u,w,mu,B,K,power,pair)
a=(u./w.u0).^power;
s=(x-mu)*B.*a;b=diag(K).'.*(a.^2);
if ~pair,y=s(3)/max(1e-9,b(3));return;end
r=s(2)/max(1e-9,b(2));
if r<.68,y=.67*r;return;end
t=s-.5*b;
v=(t(3)-t(2))/max(1e-9,b(3)+b(2)-2*K(2,3)*a(2)*a(3))+.5;
y=.67+.33*v;
end
function y=general(q,d,w,c)
k=d+1;m=linear(q,d,w);
v=m.S(2:4);l=[rv(v) abs(v)]*w.lamp_w(k,:).'+w.lamp_b(k);
L=l>=.5;
if d==0
    r=w.offT(L+1,:);t=(real(q.J(1))*q.u-r(1))/r(2);
elseif d==2
    r=w.lamp2;t=(real(m.J(1))-L*r(1)/q.s^2-r(2))/(r(3)-r(2));
else
    x=[rv([m.S(1)*.2 m.S(2)]) rv(m.E)*m.g*.02 m.U*.1];
    t=[x*.15 c./w.stdT]*w.pc_w(k,:).'+w.pc_b(k);
end
T=t>=.5;
if d==0
    g=1+2*L+T;
    f=fisher(rv(m.J),q.s,w,w.f0_center(g,:),squeeze(w.f0_scores(g,:,:)),squeeze(w.f0_gram(g,:,:)),.7,true);
elseif d==2
    if T,x=[rv(m.J) .1*m.U];else,x=[rv(m.S) m.U];end
    x=[x .1*rv(m.E) .1*abs(m.E)];
    if T,mu=w.fan2_t1_mu;B=w.fan2_t1_B;K=w.fan2_t1_K;
    else,mu=w.fan2_t0_mu;B=w.fan2_t0_B;K=w.fan2_t0_K;end
    r=fisher(x,q.s,w,mu(L+1,:),squeeze(B(L+1,:,:)),squeeze(K(L+1,:,:)),1.5,true);
    f=nac2(m,w,L,T,r);
else
    gate=0;
    if T
        x=[rv([m.J(1:4) zeros(1,6)]) m.U*.15 rv(m.E(2:3)) .1*abs(m.E)];
        gate=fisher(x,q.s,w,w.fan6_t1_mu(L+1,:),squeeze(w.fan6_t1_B(L+1,:,:)),squeeze(w.fan6_t1_K(L+1,:,:)),1,false);
    end
    f=nac6(q,w,L,T,gate,false);
end
y=[f,l,t];
end
function f=nac2(m,w,L,T,prior)
r=[prior,prior];
for i=1:2
    key=sprintf('s2%d%d_',T,i);
    a=m.S;if T&&i==2,a=m.J;end
    x=rv([a(1:4) zeros(1,6)]);
    if T
        if i==1,h=.075;g=.15;else,h=.1;g=.25;end
        x=[x h*m.U .4*rv(m.E) .4*abs(m.E) g*rv(m.V(2:4))];
    else,x=[x .1*m.U];end
    K=w.([key 'K']);b=w.([key 'b']);gap=w.([key 'gap']);
    ex=1+.5*(T~=(i==2));
    v=x*K(:)+b(L+1);a=(m.u./w.u0(2:3)).^ex.*gap;
    if diff(a)>1e-6,r(i)=max(.335,.835+.33*(v-mean(a))/diff(a));end
end
speed=mean(r);gate=prior;
if ~T
    a=w.axis2;re=real(m.J(1)-w.inv(3,1))-L*w.lamp2(1)/m.u^2;
    v=(-imag(m.J(1))+.125*re)/m.u^.75;
    gate=gate+a(4)*(.67*(v-a(1))/(a(2)-a(1))-gate);
    speed=speed+a(5)*(.67+.33*(v-a(2))/(a(3)-a(2))-speed);
end
if gate>=.335,f=max(.335,speed);else,f=gate;end
end

function y=nac6(q,w,L,T,gate,bridge)
m=linear(q,6,w);r=.5*abs(q.J([3 5]))/max(1,abs(q.J(1)));
if T
    fp=[r abs(q.V([3 5]))/max(1,abs(q.V(1)))];anchors=w.anchors6_1;
else
    fp=[.25*q.u r];anchors=w.anchors6_0;
end
gap=w.fraction6(1);dist=min(sum((anchors-fp).^2,2));
as=norm(q.V(2:2:18))/max(1,abs(q.V(1)));
trust=exp(-.5*(dist/gap^2)^2)/(1+(as/((2-T)*gap))^2);
old=gate;
if ~T
    a=[rv(m.S) imag(m.V(2:4)) abs(m.E) 1];
    K=squeeze(w.read6_0_0(:,L+1,:));
    f=(m.u/w.u0(3))^1.5*w.fan(3,:);
    g=(K*a.')./max(1e-9,K(:,1:20)*f.');
    gate=g(1)+trust*(g(2)-g(1));old=g(1);
    if bridge,y=gate;return;end
end
if ~bridge&&gate<.335,y=gate;return;end
if T
    delta=m.G.*([rv(m.E) abs(m.E)]*w.s612_B);
    v=m.J-delta;
    x=[rv([v(1:4) zeros(1,6)]) .15*m.U rv(m.E(2:3)) .1*abs(m.E) .15*rv(m.V(2:4))];
    K=squeeze(w.read6_1_1(:,L+1,:));
    F=(m.u./w.u0(:)).^2.*w.fan+squeeze(w.s612_fc(:,1,:))+m.U(1)*squeeze(w.s612_fc(:,2,:));
    F(:,[5:10,15:20])=0;
    if ~bridge
        b=w.s612_K(L+1,:);s=x*b.'+w.s612_b(L+1);t=F(2:3,:)*b(1:20).';
        if diff(t)>1e-6,old=max(.335,.835+.33*(s-mean(t))/diff(t));end
    end
else
    delta=m.G.*(abs(m.E)*w.s602_B);
    x=[rv(m.S-delta) imag(m.V(2:4)) abs(m.E)];
    K=squeeze(w.read6_0_1(:,L+1,:));
    F=(m.u./w.u0(:)).*w.fan;
end
b=K(:,1:20)*F(2:3,:).';dif=b(:,2)-b(:,1);v=K*[x 1].';
r=.835+.33*(v-mean(b,2))./max(1e-6,dif);
if bridge,r(dif<=1e-6)=.835;else,r=max(.335,r);r(dif<=1e-6)=old;end
y=r(1)+trust*(r(2)-r(1));
end
function k=slope(w,d)
v=abs(w.inv(:,1)-w.inv(1,1));k=0;
if d==4||d==5,k=-.25*(v(d+1)/v(5))^.8;
elseif d==2||d==6,k=(v(d+1)/v(7))^.8;end
end
function p=trans(q,d,w,z)
L=z(2)>=.5;T=z(3)>=.5;g=14*L+7*T;C=[0,.67,1];
r=(w.bridge(7,1)-w.bridge(1,1))/(w.bridge(d+1,1)-w.bridge(1,1));
v=zeros(1,3);
for k=1:3
    fan=(w.fan(k,1:10)+1i*w.fan(k,11:20))*(q.u/w.u0(k))^(1.5-.5*T);
    s=q.J(1:2:19)/q.s-w.bridge(d+1+g,:)-fan;
    a=q;a.J(:)=0;a.J(1:2:19)=q.u*(w.bridge(7+g,:)+r*s);
    a.I=a.J;a.I(1)=a.I(1)*exp(1i*pi/180*.35*(q.f-50));
    v(k)=nac6(a,w,L,T,0,true);
end
m=C+slope(w,d)*v;j=1+(z(1)>=m(2));
p=v(j)+(z(1)-m(j))/max(.1,m(j+1)-m(j))*(v(j+1)-v(j));
end
function [a,s]=history(q,h,x,w,p,s)
s.slot=mod(s.slot,512)+1;j=s.slot;s.valid(j)=false;
d=mod(h,7);t=mod(floor(h/7),2);
a=[h h 0 0 0];if h<0||~ismember(d,[2 4 5 6]),return;end
z=2200*q.V(2:7)/max(1,real(q.V(1)));z(1:2:5)=.5*z(1:2:5);
fp=rv(z);s.fp(j,:)=fp;s.valid(j)=true;
u=.335;v=.165;
if d==6,u=.67;if t,u=.5;end,v=.5;elseif d==2&&t,u=.5025;end
neg=-x/u>=1;pos=(x-1)/v>=1;
if d==4||d==5,aux=neg;neg=pos;pos=aux;end
elig=d==5||(d==4&&~t);wit=elig&&p<=-.6&&~pos;
opp=(d==6&&x>.5)||(d==2&&x>.95);
k=slope(w,d);shift=-.835*k;
if d==6,shift=shift*(1+.075*(1-2*t));end
if d==6,sig=.16;elseif d==4,sig=.11;else,sig=.078;end
sig=sig*(1+.35*t);r=x-[0,.67,1];
val=max(-2,min(2,log((sig^2+min(r.^2))/(sig^2+min((r-shift).^2)))));
s.votes(j,:)=[neg pos elig wit opp neg||wit val*elig val];
m=s.valid&sum((s.fp-fp).^2,2)<44^2;
b=sum(s.votes(m,:),1);a(3:4)=b(1:2);
basic=b(1)>=2&&b(2)<2;
extra=b(6)>=2&&b(2)<2&&2*b(4)>=b(3)&&b(5)<1&&b(7)>1e-7&&b(8)>1e-7;
a(5)=extra&&~basic;
if ~basic&&~extra,return;end
lo=.335;hi=.835+max(-.165,min(.165,shift));
if d==2||d==6
    lo=.335+shift;if d==6&&t,lo=.335+.825*shift;end
    hi=.835+shift;
end
if basic,a(1)=mod(h,28)+28*((x>=lo)+(x>=hi));end
if (d==4||d==5)&&~t
    b0=min(.165,shift);hi=.835+(b0+.5*(k*max(-1,min(0,p))-b0));
end
a(2)=mod(h,28)+28*((x>=lo)+(x>=hi));
end
