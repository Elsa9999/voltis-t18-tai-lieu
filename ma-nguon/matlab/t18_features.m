function [corr44,edge] = t18_features(raw,q,d)
% Dynamic features needed only for d=6 or d=4.
corr44=zeros(1,44);edge=zeros(1,19);
if d~=6&&d~=4,return;end
j=double(raw(:,1));x=double(raw(:,2:3)).*[1,-1];
x=x-mean(x,1); t=(0:3999)'*.0005+(j-j(1))*1e-6;w=exp(-2i*pi*q.f*t);
if d==6
    w=w.*exp(-1i*angle(sum(w.*x(:,2))));
    c=complex(zeros(4000,19));c(:,1)=w;
    for n=2:19,c(:,n)=c(:,n-1).*w;end
    for k=1:2
        coef=(c.'*x)*2/4000;
        x=x-real(conj(c)*coef);
    end
    u=max(.5,real(q.V(1))/2200);
    a=double(single(reshape(sum(reshape(c(:,1:2:9).*x(:,2),40,100,5),1),100,5)*sqrt(2)/40/u));
    b=double(single(sum(reshape(c(:,1).*x(:,1),40,100),1).'*sqrt(2)/40/u));
    z=[real(a(:,1)),imag(a(:,1)),real(a(:,2:5)),imag(a(:,2:5)),real(b),imag(b)];
    pos=0;
    for lag=[1,2,4,10]
        r=z(1+lag:end,:)-z(1:end-lag,:);
        k=r.'*r/size(r,1);scale=sqrt(max(1e-8,diag(k)));
        k=k./scale./scale.';
        corr44(pos+(1:11))=double(single([k(1,[2 3 4 7 8 11 12]),k(2,[3 7 11 12])]));
        pos=pos+11;
    end
else
    win=.5-.5*cos(2*pi*(0:199)'/200);
    v=win.'*reshape(w.*x(:,1),200,20);i=win.'*reshape(w.*x(:,2),200,20);
    a=unwrap(angle(v));
    if abs(q.I(1))>250
        a=a+angle(exp(1i*(angle(i.*conj(v))-angle(q.I(1)))));
    end
    p=interp1(100:200:3900,a,min(3900,max(100,(0:3999)')),'linear');
    w=w.*exp(-1i*p);
    b=.5-.5*cos(2*pi*(0:159)'/160);
    wt=[b(1:80);ones(3840,1);b(81:160)];wt=wt/sum(wt);
    A=[ones(4000,1),real(w),imag(w)];D=A.'.*wt.';
    fit=(D*A)\(D*x);res=x-A*fit;
    u=(fit(2,:)+1i*fit(3,:))/sqrt(2);ref=exp(-1i*angle(u(1)));
    r=res(:,2).*wt*sqrt(2);
    z=w*ref;p=z;
    for n=1:19,edge(n)=p.'*r;p=p.*z;end
    edge(1)=edge(1)+u(2)*ref;
end
end
