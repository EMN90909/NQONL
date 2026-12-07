Module Program
    Sub Main()
        For Each p In "name=demo version=1.0 private=true".Split(" "c)
            If Not p.Contains("=") Then Environment.Exit(1)
        Next
        Console.WriteLine("VBNET_NQONL_OK")
    End Sub
End Module
