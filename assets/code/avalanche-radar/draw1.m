function risk_lidar_viewer()
% risk_lidar_viewer - Loads risk_scored.csv and mmwave_processed.csv,
%                    outputs 6 independent 3D figures, each overlaid with mmWave scatter
%
% Fig1: Risk Overview         Fig2: Critical+High
% Fig3: Risk Classes          Fig4: Danger Flag
% Fig5: Height Map            Fig6: Radar Penetration
%
% Usage: run risk_lidar_viewer

% =========================================================================
% SETTINGS
% =========================================================================
SCRIPT_DIR  = fileparts(mfilename('fullpath'));
RISK_FILE   = 'risk_model4_filtered.csv';
LIDAR_FILE  = 'mmwave_completed.csv';

POINT_SIZE_RISK  = 20;
POINT_SIZE_LIDAR = 12;
VIEW_ELEV   = 25;
VIEW_AZIM   = -60;

% =========================================================================
% Load Risk Data
% =========================================================================
fprintf('========== Risk + mmWave Combined Viewer (6 Figures) ==========\n');

risk_path = fullfile(SCRIPT_DIR, RISK_FILE);
if ~exist(risk_path, 'file')
    error('File not found: %s\n', risk_path);
end

fprintf('Loading: %s ... ', risk_path);
try
    T_risk = readtable(risk_path, 'VariableNamingRule', 'preserve');
catch
    T_risk = readtable(risk_path);
end

raw = T_risk.Properties.VariableNames;
clean = cell(size(raw));
for ci = 1:length(raw)
    c = char(raw{ci});
    c = regexprep(c, '^\xEF\xBB\xBF', '');
    c = regexprep(c, '^\xFE\xFF', '');
    c = regexprep(c, '^\xFF\xFE', '');
    c = strtrim(c);
    clean{ci} = c;
end
m = containers.Map(lower(clean), raw);

x_r        = T_risk.(m('x'));
y_r        = T_risk.(m('y'));
z_r        = T_risk.(m('z_lidar'));
risk       = T_risk.(m('risk_score'));
risk_cls   = string(T_risk.(m('risk_class')));
is_danger  = T_risk.(m('is_danger'));
height_val = T_risk.(m('height_above_ground'));
z_mm       = T_risk.(m('z_mmwave'));
z_mm_abs   = abs(z_mm);

n_risk = length(x_r);

n_crit  = sum(risk_cls == "critical" | risk_cls == "max");
n_high  = sum(risk_cls == "high");
n_med   = sum(risk_cls == "medium");
n_low   = sum(risk_cls == "low");
n_danger = sum(is_danger == 1);
fprintf('%d risk points | Danger:%d Crit:%d High:%d Med:%d Low:%d\n', ...
        n_risk, n_danger, n_crit, n_high, n_med, n_low);

% =========================================================================
% Load mmWave Data
% =========================================================================
lidar_path = fullfile(SCRIPT_DIR, LIDAR_FILE);
if ~exist(lidar_path, 'file')
    error('File not found: %s\n', lidar_path);
end

fprintf('Loading: %s ... ', lidar_path);
try
    T_lidar = readtable(lidar_path, 'VariableNamingRule', 'preserve');
catch
    T_lidar = readtable(lidar_path);
end

raw2 = T_lidar.Properties.VariableNames;
clean2 = cell(size(raw2));
for ci = 1:length(raw2)
    c = char(raw2{ci});
    c = regexprep(c, '^\xEF\xBB\xBF', '');
    c = regexprep(c, '^\xFE\xFF', '');
    c = regexprep(c, '^\xFF\xFE', '');
    c = strtrim(c);
    clean2{ci} = c;
end
m2 = containers.Map(lower(clean2), raw2);

x_mw = T_lidar.(m2('x'));
y_mw = T_lidar.(m2('y'));
z_mw = T_lidar.(m2('z_mmwave'));

n_mw = length(x_mw);
fprintf('%d mmWave points\n', n_mw);

% =========================================================================
% mmWave scatter style
% =========================================================================
MW_COLOR = [0.40 0.55 0.80];
MW_EDGE  = [0.35 0.50 0.75];
MW_ALPHA = 0.35;

% =========================================================================
% Helper functions
% =========================================================================
    function draw_mmwave()
        h = scatter3(x_mw, y_mw, z_mw, POINT_SIZE_LIDAR, MW_COLOR, 'o', ...
                 'MarkerFaceAlpha', MW_ALPHA, 'MarkerEdgeColor', MW_EDGE);
        strip_color_datatip(h);
        add_datatip_row(h, 'Layer', repmat({'mmWave'}, n_mw, 1));
    end

    function strip_color_datatip(h)
        if isempty(h) || ~isvalid(h), return; end
        try
            rows = h.DataTipTemplate.DataTipRows;
            keep = true(size(rows));
            for i = 1:numel(rows)
                if any(strcmpi(rows(i).Label, {'Color', 'CData', 'C'}))
                    keep(i) = false;
                end
            end
            h.DataTipTemplate.DataTipRows = rows(keep);
        catch
        end
    end

    function set_value_datatip(h, label, values)
        if isempty(h) || ~isvalid(h), return; end
        try
            rows = h.DataTipTemplate.DataTipRows;
            replaced = false;
            for i = 1:numel(rows)
                if any(strcmpi(rows(i).Label, {'Color', 'CData', 'C'}))
                    rows(i) = dataTipTextRow(label, values);
                    replaced = true;
                end
            end
            if ~replaced
                rows(end+1) = dataTipTextRow(label, values);
            end
            h.DataTipTemplate.DataTipRows = rows;
        catch
        end
    end

    function add_datatip_row(h, label, values)
        if isempty(h) || ~isvalid(h), return; end
        try
            h.DataTipTemplate.DataTipRows(end+1) = dataTipTextRow(label, values);
        catch
        end
    end

    function ax = my_axes(title_txt)
        ax = gca;
        view(ax, [VIEW_AZIM, VIEW_ELEV]);
        xlabel(ax, 'X (m)');
        ylabel(ax, 'Y (m)');
        zlabel(ax, 'Z (m)');
        title(ax, title_txt);
        grid(ax, 'on');
        hold(ax, 'on');
        if ~isempty(x_r)
            xlim(ax, [min(x_r)-0.1, max(x_r)+0.1]);
            ylim(ax, [min(y_r)-0.1, max(y_r)+0.1]);
            zlim(ax, [min(z_r)-0.1, max(z_r)+0.1]);
        end
    end

% =========================================================================
% Colormap
% =========================================================================
n_cmap = 256;
cmap = jet(n_cmap);

% =========================================================================
% Fig 1: Risk Overview
% =========================================================================
figure('Name', '(1) Risk Overview', 'NumberTitle', 'off', ...
       'Position', [50, 200, 1000, 750]);

draw_mmwave();
hold on;

h1 = scatter3(x_r, y_r, z_r, POINT_SIZE_RISK, risk, '.');
set_value_datatip(h1, 'Risk Score', risk);
add_datatip_row(h1, 'Risk Class', cellstr(risk_cls));

colormap(gca, cmap); caxis([0 1]);
cb = colorbar; cb.Label.String = 'Risk Score  (Blue=Safe ~ Red=Danger)';
my_axes('(1) Risk Overview  (Blue=Safe ~ Red=Danger)');

% =========================================================================
% Fig 2: Critical + High
% =========================================================================
figure('Name', '(2) Critical+High', 'NumberTitle', 'off', ...
       'Position', [100, 150, 1000, 750]);

draw_mmwave();
hold on;

low_idx = risk_cls == "low" | risk_cls == "medium";
if any(low_idx)
    h2a = scatter3(x_r(low_idx), y_r(low_idx), z_r(low_idx), ...
        POINT_SIZE_RISK*0.5, [0.6 0.6 0.6], '.', 'DisplayName', 'Low / Med');
    set_value_datatip(h2a, 'Risk Class', cellstr(risk_cls(low_idx)));
    add_datatip_row(h2a, 'Risk Score', risk(low_idx));
end

hi_idx = risk_cls == "high";
if any(hi_idx)
    h2b = scatter3(x_r(hi_idx), y_r(hi_idx), z_r(hi_idx), ...
        POINT_SIZE_RISK*1.5, [0.95 0.55 0.05], 'o', 'filled', 'DisplayName', 'High');
    set_value_datatip(h2b, 'Risk Class', cellstr(risk_cls(hi_idx)));
    add_datatip_row(h2b, 'Risk Score', risk(hi_idx));
end

crit_idx = risk_cls == "critical" | risk_cls == "max";
if any(crit_idx)
    h2c = scatter3(x_r(crit_idx), y_r(crit_idx), z_r(crit_idx), ...
        POINT_SIZE_RISK*2.5, [1.0 0.05 0.05], '^', 'filled', 'DisplayName', 'Critical');
    set_value_datatip(h2c, 'Risk Class', cellstr(risk_cls(crit_idx)));
    add_datatip_row(h2c, 'Risk Score', risk(crit_idx));
end

legend('Location', 'northeast');
my_axes('(2) Critical+High  (Gray=Low/Med, Orange=High, Red=Critical)');

% =========================================================================
% Fig 3: Risk Classes
% =========================================================================
figure('Name', '(3) Risk Classes', 'NumberTitle', 'off', ...
       'Position', [150, 100, 1000, 750]);

draw_mmwave();
hold on;

cls_list = {"low",      [0.10 0.50 0.80]; ...
            "medium",   [0.20 0.75 0.30]; ...
            "high",     [0.95 0.60 0.10]; ...
            "critical", [0.90 0.10 0.10]; ...
            "max",      [1.00 0.00 0.00]};
cls_legend = {"Low", "Medium", "High", "Critical", "Max"};

for i = 1:size(cls_list, 1)
    idx = strcmp(risk_cls, cls_list{i,1});
    if ~any(idx), continue; end
    h3 = scatter3(x_r(idx), y_r(idx), z_r(idx), ...
        POINT_SIZE_RISK, cls_list{i,2}, '.', 'DisplayName', cls_legend{i});
    set_value_datatip(h3, 'Risk Class', cellstr(risk_cls(idx)));
    add_datatip_row(h3, 'Risk Score', risk(idx));
end

legend('Location', 'northeast');
my_axes('(3) Risk Classes  (Blue=Low, Green=Med, Orange=High, Red=Crit, DarkRed=Max)');

% =========================================================================
% Fig 4: Danger Flag
% =========================================================================
figure('Name', '(4) Danger Flag', 'NumberTitle', 'off', ...
       'Position', [200, 50, 1000, 750]);

draw_mmwave();
hold on;

safe_idx = is_danger == 0;
dang_idx = is_danger == 1;

if any(safe_idx)
    h4a = scatter3(x_r(safe_idx), y_r(safe_idx), z_r(safe_idx), ...
        POINT_SIZE_RISK*0.5, [0.4 0.6 0.8], '.', 'DisplayName', 'Safe');
    set_value_datatip(h4a, 'Danger Flag', repmat({'Safe (0)'}, nnz(safe_idx), 1));
end

if any(dang_idx)
    h4b = scatter3(x_r(dang_idx), y_r(dang_idx), z_r(dang_idx), ...
        POINT_SIZE_RISK*2.5, [1.0 0.05 0.05], '^', 'filled', 'DisplayName', 'Danger');
    set_value_datatip(h4b, 'Danger Flag', repmat({'Danger (1)'}, nnz(dang_idx), 1));
end

legend('Location', 'northeast');
my_axes('(4) Danger Flag  (Blue=Safe, Red=Danger)');

% =========================================================================
% Fig 5: Height Map
% =========================================================================
figure('Name', '(5) Height Map', 'NumberTitle', 'off', ...
       'Position', [250, 0, 1000, 750]);

draw_mmwave();
hold on;

h5 = scatter3(x_r, y_r, z_r, POINT_SIZE_RISK, height_val, '.');
set_value_datatip(h5, 'Snow Thickness (m)', height_val);
add_datatip_row(h5, 'LiDAR Surface z (m)', z_r);
add_datatip_row(h5, 'mmWave Layer z (m)', z_mm);

colormap(gca, cmap); caxis([0 0.18]);
cb5 = colorbar; cb5.Label.String = 'Snow Thickness (m)  =  LiDAR z - mmWave z';

my_axes(sprintf(['(5) Snow Thickness  (Blue=Thin ~ Red=Thick)  h=[%.3f, %.3f] m\n' ...
                 'Color is thickness, not terrain elevation. Point Z is LiDAR surface; depressions are often thicker'], ...
                min(height_val), max(height_val)));

% =========================================================================
% Fig 6: Radar Penetration
% =========================================================================
figure('Name', '(6) Radar Penetration', 'NumberTitle', 'off', ...
       'Position', [300, -50, 1000, 750]);

draw_mmwave();
hold on;

h6 = scatter3(x_r, y_r, z_r, POINT_SIZE_RISK, z_mm_abs, '.');
set_value_datatip(h6, 'Radar Penetration |z_mmwave| (m)', z_mm_abs);
add_datatip_row(h6, 'mmWave z (m)', z_mm);

cmap6 = [linspace(0.05, 0.30, n_cmap)', ...
         linspace(0.20, 0.70, n_cmap)', ...
         linspace(0.70, 1.00, n_cmap)'];
colormap(gca, cmap6); caxis([min(z_mm_abs) max(z_mm_abs)]);
cb6 = colorbar; cb6.Label.String = 'Radar Penetration |z_mmwave| (m)';

my_axes('(6) Radar Penetration  (Dark Blue=Shallow ~ Light Blue=Deep)');

fprintf('\nAll 6 figures rendered.\n');
end   