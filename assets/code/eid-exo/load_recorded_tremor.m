function load_recorded_tremor(dataFile)
% load_recorded_tremor  读取 030 患者右腕实测震颤数据，构造成 timeseries
%
%   数据列结构（逗号分隔，无表头，100 Hz）：
%       列1 : 时间 t  (s)
%       列2 : 加速度 Acc_X  (g)
%       列3 : 加速度 Acc_Y  (g)
%       列4 : 加速度 Acc_Z  (g)
%       列5 : 陀螺仪 Gyro_X  (rad/s)
%       列6 : 陀螺仪 Gyro_Y  (rad/s)
%       列7 : 陀螺仪 Gyro_Z  (rad/s)
%
%   用法：
%       load_recorded_tremor                          % 默认 Relaxed 静息数据
%       load_recorded_tremor('030_HoldWeight_RightWrist.txt')
%       load_recorded_tremor('030_StretchHold_RightWrist.txt')
%
%   输出（写入基础工作区）：
%       t          : 时间向量 (s)
%       tremor_ts  : timeseries，信号为 Z 轴陀螺仪 Gyro_Z (rad/s)

% ---------------- 默认数据文件与路径 ----------------
dataDir = fullfile(fileparts(mfilename('fullpath')), '..', 'data');
if nargin < 1 || isempty(dataFile)
    dataFile = '030_Relaxed_RightWrist.txt';
end
dataPath = fullfile(dataDir, dataFile);

% ---------------- 读取 ----------------
if ~exist(dataPath, 'file')
    error('找不到数据文件: %s', dataPath);
end

raw = readmatrix(dataPath);   % 逗号分隔纯数字，可直接读成矩阵

% ---------------- 列数校验 ----------------
if size(raw, 2) < 7
    error('数据列数不足 7 列（实际 %d 列），请检查文件格式。', size(raw, 2));
end

% ---------------- 抽取时间与 Z 轴陀螺仪 ----------------
t      = raw(:, 1);          % 时间 (s)
gyro_z = raw(:, 7);          % Gyro_Z (rad/s)

% 去掉可能存在的非法值（NaN / Inf），防止 timeseries 报错
valid = isfinite(t) & isfinite(gyro_z);
t      = t(valid);
gyro_z = gyro_z(valid);

% ---------------- 构造 timeseries ----------------
tremor_ts = timeseries(gyro_z, t, 'Name', 'RecordedTremor_GyroZ');
tremor_ts.DataInfo.Units = 'rad/s';
tremor_ts.TimeInfo.Units = 'seconds';

% ---------------- 写入基础工作区 ----------------
assignin('base', 't', t);
assignin('base', 'tremor_ts', tremor_ts);

fprintf('[load_recorded_tremor] 已载入 %s\n', dataFile);
fprintf('                      采样点数 = %d，时长 = %.2f s\n', numel(t), t(end));
fprintf('                      Gyro_Z 幅值范围 = [%.4f, %.4f] rad/s\n', ...
    min(gyro_z), max(gyro_z));
end
