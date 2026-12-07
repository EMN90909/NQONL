void main() {
  final parts = 'name=demo version=1.0 private=true'.trim().split(RegExp(r' +'));
  if (!parts.every((p) => p.contains('='))) throw StateError('fail');
  print('DART_NQONL_OK');
}
