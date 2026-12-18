c      = 3e8;
f      = [2.4e9 5e9];          % 2.4 GHz and 5 GHz
lambda = c ./ f;
blue   = [0.38 0.45 0.95];
pink   = [0.88 0.00 0.55];
teal   = [0.10 0.65 0.60];
purple = [0.55 0.35 0.80];
% Range = distance where received power hits the sensitivity level
range_fn = @(f, extra) 10.^((Pt + G - extra - Sens - 20*log10(f) - 20*log10(4*pi/c))/20);

R = [range_fn(f(1),0)     range_fn(f(1),Lobs);    % 2.4 GHz: no obstacle, obstacle
     range_fn(f(2),0)     range_fn(f(2),Lobs)];   % 5 GHz

figure('Name','Figure 6.4','Color','w');
b = bar(R, 'grouped');
b(1).FaceColor = blue;  b(2).FaceColor = pink;
set(gca, 'XTickLabel', {'2.4 GHz','5 GHz'});
ylabel('Range (m)');
title('Usable range per band');
legend('No obstacle','10 dB obstacle');
grid on;

fprintf('Range 2.4 GHz: %.0f m (no obstacle), %.0f m (obstacle)\n', R(1,1), R(1,2));
fprintf('Range 5 GHz:   %.0f m (no obstacle), %.0f m (obstacle)\n', R(2,1), R(2,2));

