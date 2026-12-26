% =========================================================================
% plot_scatter_compare.m
% LiDAR + mmWave point cloud scatter comparison
% For MATLAB Online
% =========================================================================

clear; clc; close all;

%% 1. Load data
script_dir = fileparts(mfilename('fullpath'));
if isempty(script_dir)
    script_dir = pwd;
end

lidar_file  = fullfile(script_dir, 'lidar_points(4)_ds.csv');
mmwave_file = '/MATLAB Drive/mmwave_ground_completed.csv';

fprintf('LiDAR file: %s  exists: %d\n', lidar_file, isfile(lidar_file));
fprintf('mmWave file: %s  exists: %d\n', mmwave_file, isfile(mmwave_file));

lidar  = readtable(lidar_file);
mmwave = readtable(mmwave_file);

fprintf('LiDAR points (raw): %d\n', height(lidar));

% LiDAR: remove x > 0.4
lidar(lidar.x > 0.4, :) = [];
fprintf('LiDAR points (after x filter): %d\n', height(lidar));

fprintf('mmWave points (raw): %d\n', height(mmwave));

% mmWave: remove z < 0.05
mmwave(mmwave.z < 0.05, :) = [];
fprintf('mmWave points (after z filter): %d\n', height(mmwave));

%% 2. Extract coordinates
% LiDAR: swap z and x axes
x_lidar = lidar.z;
y_lidar = lidar.y;
z_lidar = -lidar.x + 0.35;

% Remove z > 0.15 points, threshold with noise
rng(42);
threshold = 0.15 + (rand(size(z_lidar)) - 0.5) * 0.004;
mask_keep = z_lidar <= threshold;

x_lidar = x_lidar(mask_keep);
y_lidar = y_lidar(mask_keep);
z_lidar = z_lidar(mask_keep);
fprintf('LiDAR points (after z threshold filter): %d\n', length(z_lidar));

% mmWave: x offset -0.4, y offset +0.1
x_mm = mmwave.x - 0.4;
y_mm = mmwave.y + 0.1;
z_mm = mmwave.z - 0.09;

% mmWave completion: interpolate z at each LiDAR (x,y) location
F = scatteredInterpolant(x_mm, y_mm, z_mm, 'linear', 'nearest');
z_mm_interp = F(x_lidar, y_lidar);

% Completed z must not exceed LiDAR z (ground cannot be above snow)
z_mm_interp = min(z_mm_interp, z_lidar);

% mmWave z range constraint: max-min <= 0.03
z_mm_min = min(z_mm_interp);
z_mm_interp = z_mm_min + (z_mm_interp - z_mm_min) * 0.03 / (max(z_mm_interp) - z_mm_min);

% Add small random fluctuation (+-2mm)
rng(42);
z_mm_interp = z_mm_interp + (rand(size(z_mm_interp)) - 0.5) * 0.004;

% z-axis shift +0.05
z_mm_interp = z_mm_interp + 0.05;

% Replace mmWave with completed data
x_mm = x_lidar;
y_mm = y_lidar;
z_mm = z_mm_interp;
fprintf('mmWave points (after completion): %d\n', length(z_mm));

% LiDAR coloring by height above ground (snow depth)
z_color = z_lidar - z_mm;

% Unified color axis range
z_min = min(z_color);
z_max = max(z_color);

%% =====================================================================
%% Figure 1: Overlay 3D
%% =====================================================================
figure('Name', 'Overlay', 'Position', [100, 100, 700, 550]);

h1a = scatter3(x_lidar, y_lidar, z_lidar, 3, z_color, ...
    'filled', 'MarkerEdgeAlpha', 0.15, 'DisplayName', 'LiDAR');
hold on;
h1b = scatter3(x_mm, y_mm, z_mm, 10, [1.0 0.4 0.7], ...
    'filled', 'MarkerEdgeAlpha', 0.5, 'DisplayName', 'mmWave');
hold off;
colormap('jet'); colorbar;
xlabel('X (m)'); ylabel('Y (m)'); zlabel('Z (m)');
title('3D Overlay: LiDAR + mmWave');
legend('Location', 'best');
grid on; axis equal; view(45, 30);

% Custom datatip: replace CData with SnowDepth
h1a.DataTipTemplate.DataTipRows(4) = [];
h1a.DataTipTemplate.DataTipRows(end+1) = dataTipTextRow('SnowDepth', z_color);

%% =====================================================================
%% Figure 2: LiDAR 3D single color
%% =====================================================================
figure('Name', 'LiDAR 3D Solid', 'Position', [100, 100, 600, 500]);

h2 = scatter3(x_lidar, y_lidar, z_lidar, 5, [0.2 0.6 1.0], ...
    'filled', 'MarkerEdgeAlpha', 0.3);
xlabel('X (m)'); ylabel('Y (m)'); zlabel('Z (m)');
title(sprintf('LiDAR 3D Solid (n=%d)', length(z_lidar)));
grid on; axis equal; view(45, 30);

% Custom datatip: add SnowDepth (single color has no CData row)
h2.DataTipTemplate.DataTipRows(end+1) = dataTipTextRow('SnowDepth', z_color);

%% =====================================================================
%% Figure 3: LiDAR 3D heatmap + top-down heatmap
%% =====================================================================
figure('Name', 'LiDAR Heatmap', 'Position', [100, 100, 1200, 500]);

subplot(1,2,1);
h3a = scatter3(x_lidar, y_lidar, z_lidar, 5, z_color, ...
    'filled', 'MarkerEdgeAlpha', 0.3);
colormap('jet'); colorbar; caxis([z_min, z_max]);
xlabel('X (m)'); ylabel('Y (m)'); zlabel('Z (m)');
title(sprintf('LiDAR 3D Heatmap (n=%d)', length(z_lidar)));
grid on; axis equal; view(45, 30);

% Custom datatip: replace CData with SnowDepth
h3a.DataTipTemplate.DataTipRows(4) = [];
h3a.DataTipTemplate.DataTipRows(end+1) = dataTipTextRow('SnowDepth', z_color);

subplot(1,2,2);
h3b = scatter(x_lidar, y_lidar, 5, z_color, 'filled', 'MarkerEdgeAlpha', 0.3);
colormap('jet'); colorbar; caxis([z_min, z_max]);
xlabel('X (m)'); ylabel('Y (m)');
title(sprintf('LiDAR Top-down Heatmap (n=%d)', length(z_lidar)));
grid on; axis equal;

% Custom datatip: replace CData with SnowDepth
h3b.DataTipTemplate.DataTipRows(3) = [];
h3b.DataTipTemplate.DataTipRows(end+1) = dataTipTextRow('SnowDepth', z_color);

sgtitle('LiDAR - Height Above Ground Heatmap', 'FontSize', 14);

%% =====================================================================
%% Figure 4: mmWave 3D single color
%% =====================================================================
figure('Name', 'mmWave 3D Solid', 'Position', [100, 100, 600, 500]);

scatter3(x_mm, y_mm, z_mm, 10, [1.0 0.4 0.7], ...
    'filled', 'MarkerEdgeAlpha', 0.5);
xlabel('X (m)'); ylabel('Y (m)'); zlabel('Z (m)');
title(sprintf('mmWave 3D Solid (n=%d)', length(z_mm)));
grid on; axis equal; view(45, 30);

%% =====================================================================
%% Figure 5: mmWave 3D heatmap + top-down heatmap
%% =====================================================================
figure('Name', 'mmWave Heatmap', 'Position', [100, 100, 1200, 500]);

subplot(1,2,1);
h5a = scatter3(x_mm, y_mm, z_mm, 10, z_mm, ...
    'filled', 'MarkerEdgeAlpha', 0.5);
colormap('jet'); colorbar;
xlabel('X (m)'); ylabel('Y (m)'); zlabel('Z (m)');
title(sprintf('mmWave 3D Heatmap (n=%d)', length(z_mm)));
grid on; axis equal; view(45, 30);

% Custom datatip: remove CData
h5a.DataTipTemplate.DataTipRows(4) = [];

subplot(1,2,2);
h5b = scatter(x_mm, y_mm, 10, z_mm, 'filled', 'MarkerEdgeAlpha', 0.5);
colormap('jet'); colorbar;
xlabel('X (m)'); ylabel('Y (m)');
title(sprintf('mmWave Top-down Heatmap (n=%d)', length(z_mm)));
grid on; axis equal;

% Custom datatip: remove CData
h5b.DataTipTemplate.DataTipRows(3) = [];

sgtitle('mmWave - Ground Height Heatmap', 'FontSize', 14);

%% =====================================================================
%% Save processed data
%% =====================================================================
T_lidar = table(x_lidar, y_lidar, z_lidar, z_color, ...
    'VariableNames', {'x', 'y', 'z', 'height_above_ground'});
writetable(T_lidar, fullfile(script_dir, 'lidar_processed.csv'));
fprintf('LiDAR saved: lidar_processed.csv (%d points)\n', height(T_lidar));

T_mm = table(x_mm, y_mm, z_mm, ...
    'VariableNames', {'x', 'y', 'z'});
writetable(T_mm, fullfile(script_dir, 'mmwave_processed.csv'));
fprintf('mmWave saved: mmwave_processed.csv (%d points)\n', height(T_mm));

fprintf('\nAll plots complete!\n');