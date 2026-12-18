function q = t18_spectrum(raw)
% 4000 x 3 signed ADC. No Signal Processing Toolbox required.
assert(isequal(size(raw),[4000,3]) && isa(raw,'int16'))
q=struct('V',zeros(1,19),'I',zeros(1,19),'f',0,'reason',0);
j=double(raw(:,1)); a=double(raw(:,2:3));
if any(abs(a(:))>=32760), q.reason=2;return;end
if max(abs(diff(j)))>50 || max(abs(j-j(1)))>500, q.reason=3;return;end
if max(a(:,1))-min(a(:,1))<=2, q.reason=4;return;end
t=(0:3999)'*.0005+(j-j(1))*1e-6;
x=a-mean(a,1); x(:,2)=-x(:,2);
persistent w100 w4 w200 den
if isempty(w4)
    win=@(n) .5-.5*cos(2*pi*(0:n-1)'/n);
    w100=win(100);w4=win(4000)/2000;w200=win(200)*sqrt(2)/100;
    den=sum(w4.*(((-2000:1999)'*.0005).^2));
end
b=w100.'*reshape(x(:,1).*exp(-2i*pi*50*t),100,40);
rough=angle(sum(b(2:end).*conj(b(1:end-1))))/(2*pi*.05);
f=50+rough*(abs(rough)>.4);s=t-1;
for k=1:2
    a1=x(:,1).*exp(-2i*pi*f*s).*w4;
    b=sum(a1);d=imag(sum(a1.*s)*conj(b))/(2*pi*max(1e-9,den*abs(b)^2));
    f=f+max(-2,min(2,d));
end
if f<47||f>53||abs(rough)>3.2, q.reason=5;return;end
wave=exp(-2i*pi*f*t);
v=reshape(x(:,1),200,20).*w200; curr=reshape(x(:,2),200,20).*w200;
u=sum(v.*reshape(wave,200,20),1);
if min(abs(u))<=1||mean(abs(u))<.5*sqrt(mean(x(:,1).^2)), q.reason=4;return;end
bias=mean(a(:,2))*5/32768;
if bias<=1.5 || bias>=3.5, q.reason=11;return;end
sig=std(reshape(a(:,2),200,20),1,1);
if max(sig)-min(sig)>500, q.reason=12;return;end
p=reshape(wave,200,20).*conj(u./abs(u));
c=p;
for n=1:19
    q.V(n)=mean(sum(c.*v,1));q.I(n)=mean(sum(c.*curr,1));
    c=c.*p;
end
q.f=f;q.V(1)=mean(abs(u));
end
