# person-web

个人项目档案（静态站点）：<https://goose-big.github.io/person-web/>

## 结构

```
index.html            首页：左侧信息栏 + 项目索引（悬停出缩略图，可按方向筛选）
projects/*.html       每个项目一页：左栏规格/技术栈/文档，右栏概览、设计、图集、代码
assets/css/style.css  样式（构建时内联进页面，这里是副本）
assets/js/site.js     交互（筛选、悬停预览、代码复制、灯箱）
assets/img/<slug>/    WebP 现场图，长边 1280，另含 4:3 卡片缩略图
assets/code/<slug>/   项目源码副本
```

新增项目：在 `content.py` 加一条记录，重新构建即可，图片压缩、缩略图、代码入库都会自动完成。

纯静态，无第三方请求，部署在 `main` 分支根目录。
