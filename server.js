/**
 * 作品集站点本地服务器
 * - 提供静态文件服务
 * - 图片上传接口 (POST /api/upload) — 自动压缩为 WebP
 * - 上传文件列表 (GET /api/uploads)
 *
 * 启动命令：node server.js
 * 访问地址：http://localhost:3000
 *
 * 依赖安装：npm install
 * 可选（推荐）：npm install sharp （启用图片自动压缩）
 */

const express = require('express');
const multer = require('multer');
const path = require('path');
const fs = require('fs');

// 尝试加载 sharp（可选依赖，未安装时自动降级）
let sharp = null;
try {
  sharp = require('sharp');
} catch (e) {
  console.log('[server] sharp 未安装，图片将原样保存（建议运行 npm install sharp 以启用自动压缩）');
}

const app = express();
const PORT = process.env.PORT || 3000;

// 确保 uploads 目录存在
const uploadsDir = path.join(__dirname, 'uploads');
if (!fs.existsSync(uploadsDir)) {
  fs.mkdirSync(uploadsDir, { recursive: true });
}

// multer 配置：先存到内存，压缩后再写入磁盘
const storage = multer.memoryStorage();

const upload = multer({
  storage: storage,
  limits: { fileSize: 10 * 1024 * 1024 }, // 10MB
  fileFilter: function (req, file, cb) {
    const allowed = /\.(jpg|jpeg|png|gif|webp|svg|bmp)$/i;
    const ext = path.extname(file.originalname).toLowerCase();
    const isImageMime = file.mimetype.startsWith('image/');

    if (allowed.test(ext) && isImageMime) {
      cb(null, true);
    } else {
      cb(new Error('只允许上传图片文件 (jpg, png, gif, webp, svg, bmp) 且必须是有效的图片类型'));
    }
  }
});

// CORS
app.use(function (req, res, next) {
  res.header('Access-Control-Allow-Origin', '*');
  res.header('Access-Control-Allow-Headers', 'Content-Type');
  if (req.method === 'OPTIONS') {
    return res.sendStatus(200);
  }
  next();
});

// 静态文件服务
app.use(express.static(__dirname));
app.use('/uploads', express.static(uploadsDir));

// 图片上传接口
app.post('/api/upload', upload.single('file'), async function (req, res) {
  if (!req.file) {
    return res.status(400).json({ error: '未选择文件' });
  }

  const timestamp = Date.now();

  try {
    if (sharp && req.file.mimetype !== 'image/svg+xml' && req.file.mimetype !== 'image/gif') {
      // sharp 可用 → 压缩为 WebP，最大宽度 1920px，质量 80
      const webpBuffer = await sharp(req.file.buffer)
        .resize({ width: 1920, withoutEnlargement: true })
        .webp({ quality: 80 })
        .toBuffer();

      const filename = timestamp + '.webp';
      const filepath = path.join(uploadsDir, filename);
      fs.writeFileSync(filepath, webpBuffer);

      const url = '/uploads/' + filename;
      return res.json({ url: url, filename: filename, size: webpBuffer.length, compressed: true });
    } else {
      // SVG / GIF 或 sharp 不可用 → 原样保存
      const safeName = Buffer.from(req.file.originalname, 'latin1').toString('utf8');
      const ext = path.extname(safeName) || '.png';
      const filename = timestamp + ext;
      const filepath = path.join(uploadsDir, filename);
      fs.writeFileSync(filepath, req.file.buffer);

      const url = '/uploads/' + filename;
      return res.json({ url: url, filename: filename, size: req.file.size, compressed: false });
    }
  } catch (e) {
    console.error('[server] 图片处理失败:', e.message);
    return res.status(500).json({ error: '图片处理失败：' + e.message });
  }
});

// 诊断数据收集接口（repair.html 自动发到服务器）
app.post('/api/dump', function (req, res) {
  var body = '';
  req.on('data', function(chunk) { body += chunk; });
  req.on('end', function() {
    try {
      var filepath = path.join(__dirname, 'dump_result.txt');
      fs.writeFileSync(filepath, body, 'utf8');
      console.log('[server] 诊断数据已保存到 dump_result.txt');
      res.json({ ok: true });
    } catch(e) {
      res.status(500).json({ error: e.message });
    }
  });
});

// 文件列表 API
app.get('/api/uploads', function (req, res) {
  fs.readdir(uploadsDir, function (err, files) {
    if (err) return res.json({ files: [] });
    const result = files.map(function (f) {
      return {
        name: f,
        url: '/uploads/' + f,
        stats: fs.statSync(path.join(uploadsDir, f))
      };
    });
    // 按修改时间倒序
    result.sort(function (a, b) { return b.stats.mtimeMs - a.stats.mtimeMs; });
    res.json({ files: result.map(function (r) { return { name: r.name, url: r.url }; }) });
  });
});

// 全局错误处理
app.use(function (err, req, res, next) {
  if (err instanceof multer.MulterError) {
    if (err.code === 'LIMIT_FILE_SIZE') {
      return res.status(413).json({ error: '文件过大，最大允许 10MB' });
    }
    return res.status(400).json({ error: '上传错误：' + err.message });
  }
  console.error('[server] 未捕获错误:', err);
  res.status(500).json({ error: '服务器内部错误' });
});

// 启动
app.listen(PORT, function () {
  console.log('========================================');
  console.log('  作品集站点服务器已启动');
  console.log('  地址: http://localhost:' + PORT);
  console.log('  上传: POST /api/upload');
  console.log('  列表: GET  /api/uploads');
  if (sharp) {
    console.log('  图片压缩: 已启用 (WebP, 1920px, q80)');
  } else {
    console.log('  图片压缩: 未启用 (npm install sharp 开启)');
  }
  console.log('========================================');
});
