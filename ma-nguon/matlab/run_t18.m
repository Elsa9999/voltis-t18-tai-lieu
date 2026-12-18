function run_t18(sets)
% Run without labels. Only benchmark/reset schedules select the model outside t18_predict.
if nargin<1,sets={'ref','site','session'};end
root=fileparts(fileparts(mfilename('fullpath')));
D=fullfile(root,'check','mat');
for c=1:numel(sets)
    k=sets{c};
    file=fopen(fullfile(D,[k '.txt']),'r');
    schedule=textscan(file,'%s %f');fclose(file);
    adc=fopen(fullfile(root,'samples','signal.bin'),'rb','ieee-le');
    out=fopen(fullfile(D,['mat_' k '.csv']),'w');
    assert(adc~=-1 && out~=-1)
    fprintf(out,'i,reason,d,g4c,n17,t18,forced,neg,pos,extra,f,u,x,lamp,pc,p\n');
    ix=0;tic;
    for group=1:numel(schedule{1})
        w=load(fullfile(D,[schedule{1}{group} '.mat']));s=[];
        for i=1:schedule{2}(group)
            raw=fread(adc,[3,4000],'*int16').';
            [a,s]=t18_predict(raw,w,s);assert(~a.duplicate)
            if i<=3 || i==schedule{2}(group)
                [b,s]=t18_predict(raw,w,s);
                assert(b.duplicate && a.t18==b.t18 && a.reason==b.reason)
            end
            fprintf(out,'%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g\n',...
             ix,a.reason,a.d,a.g4c,a.n17,a.t18,a.forced,a.neg,a.pos,a.extra,a.f,a.u,a.x,a.lamp,a.pc,a.p);
            ix=ix+1;
        end
        fprintf('%s %d %d %.2f s\n',k,group,ix,toc);
    end
    assert(isempty(fread(adc,1,'*int16'))&&ix==8249)
    fclose(adc);fclose(out);
end
end
