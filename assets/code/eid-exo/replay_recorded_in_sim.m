function replay_recorded_in_sim(dataFile)
% replay_recorded_in_sim  把 030 患者实测震颤数据接入 EID 模型并回放
%
%   功能：把模型里的理想正弦源 TremorTorque 替换成 From Workspace，
%         灌入真实 Z 轴陀螺仪数据，跑一次仿真，在示波器里看 EID 抵消效果。
%
%   用法：
%       replay_recorded_in_sim                              % 默认 Relaxed 静息数据
%       replay_recorded_in_sim('030_HoldWeight_RightWrist.txt')
%
%   注意：
%       1. 本脚本只做“原始波形回放”，不验证 PhaseResidual 是否趋零。
%          真实震颤是多频率混合，PhaseResidual 不会像单频正弦那样趋零，
%          这是预期现象，不是 bug。
%       2. 请先确认本目录下 eid_phase_teaching.slx 是修正后的版本，
%          且 MATLAB 工作区里没有同名的旧模型（必要时先 clear all; bdclose all）。

if nargin < 1 || isempty(dataFile)
    dataFile = '030_Relaxed_RightWrist.txt';
end

thisDir  = readma
model    = 'eid_phase_teaching';
modelFile = fullfile(thisDir, [model '.slx']);

% ---------------- 1. 载入模型参数与实测数据 ----------------
run(fullfile(thisDir, 'build_eid_phase_teaching.m'));   % 载入教学模型基础参数
load_recorded_tremor(dataFile);                         % 载入实测数据 -> t, tremor_ts

% ---------------- 2. 打开模型 ----------------
% 强制从磁盘重新加载干净模型：丢弃上次运行留在内存里的改动（Sin->From Workspace），
% 保证重复运行时始终从原始状态开始，不会残留已连好的线。
if bdIsLoaded(model)
    bdclose(model);
end
load_system(modelFile);

% ---------------- 3. 把正弦源替换成 From Workspace ----------------
srcBlock = [model '/TremorTorque'];
newBlock = [model '/RecordedTremor'];

if strcmp(get_param(srcBlock, 'BlockType'), 'Sin')
    % 原 TremorTorque(SID=1) 连向的 6 个下游输入端口（端口均为 in:1）
    dst = {'EIDBandPass/1', 'DerivativeFilter/1', 'BaselineResidual/1', ...
           'PhaseResidual/1', 'EstimateMux/1', 'LogMux/1'};

    % 记录原信号源的位置，替换后放回原位，避免图乱
    pos = get_param(srcBlock, 'Position');

    % 【关键】先显式删掉这 6 条分支线。
    % 这 6 条线在原模型里是“一条 Line 带 6 个 Branch”的结构，
    % delete_block 对这种分支结构可能残留线段，导致随后 add_line 报
    % "The destination port already has a line connection"。
    for k = 1:numel(dst)
        try
            delete_line(model, 'TremorTorque/1', dst{k});
        catch
            % 该端口本无线，忽略
        end
    end
    delete_block(srcBlock);

    % 显式指定 100 Hz 采样时间。用 '-1'（继承）会触发
    % "Source block specifies -1 sample time" 诊断警告；
    % From Workspace 默认 Interpolate=on，会按 timeseries 的时间向量
    % 在不均匀的采集时间点之间插值，不会丢失真实时间信息。
    add_block('simulink/Sources/From Workspace', newBlock, ...
        'VariableName', 'tremor_ts', ...
        'SampleTime',   '0.01', ...
        'Position',     pos);

    for k = 1:numel(dst)
        try
            add_line(model, 'RecordedTremor/1', dst{k}, 'autorouting', 'on');
        catch err
            warning('连线 %s 失败: %s', dst{k}, err.message);
        end
    end
    fprintf('[replay] 已将正弦源替换为 From Workspace (tremor_ts)\n');
else
    fprintf('[replay] TremorTorque 已不是 Sin，跳过替换。当前类型: %s\n', ...
        get_param(srcBlock, 'BlockType'));
end

% ---------------- 4. 设置仿真时长并运行 ----------------
% 注意：t 由 load_recorded_tremor 写入“基础工作区”，本函数工作区里没有，
% 必须用 evalin 从 base 取，不能直接用 t(end)，否则报“未定义变量 t”。
tv = evalin('base', 't');
set_param(model, 'StopTime', num2str(tv(end)));
sim(model);

fprintf('[replay] 仿真完成，请在 EstimateScope / ResidualScope 查看抵消效果。\n');
end
