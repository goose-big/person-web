clear; clc; close all;

scriptDir = fileparts(mfilename('fullpath'));

in_file  = 'risk_model4.csv';
out_file = 'risk_model4_filtered.csv';

Z_THRESHOLD = 0.129;

T = readtable(fullfile(scriptDir, in_file));
fprintf('读取: %s  (%d 行)\n', in_file, height(T));

z_lidar = T.z_lidar;
z_before = z_lidar;

mask_keep = z_lidar <= Z_THRESHOLD;
T = T(mask_keep, :);

n_removed = sum(~mask_keep);
fprintf('去除 z_lidar > %.3f 的点: %d 行\n', Z_THRESHOLD, n_removed);
fprintf('剩余: %d 行\n', height(T));

fprintf('  z_lidar 去除前: [%.4f, %.4f]  均值: %.4f  标准差: %.4f\n', ...
    min(z_before), max(z_before), mean(z_before), std(z_before));
fprintf('  z_lidar 去除后: [%.4f, %.4f]  均值: %.4f  标准差: %.4f\n', ...
    min(T.z_lidar), max(T.z_lidar), mean(T.z_lidar), std(T.z_lidar));

if ~isempty(T)
    writetable(T, fullfile(scriptDir, out_file));
    fprintf('导出: %s\n', out_file);
else
    fprintf('[WARN] 过滤后数据为空，未导出\n');
end