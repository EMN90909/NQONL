package nqonl
import("context";"testing")
func TestRecords(t *testing.T){var got string;err:=Records(context.Background(),"python3","../../binding-fixture.nqonl",func(b []byte)error{got+=string(b);return nil});if err!=nil||got!="{\"id\":18446744073709551615,\"text\":\"true\"}"{t.Fatalf("%s %v",got,err)}}
